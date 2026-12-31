/*
 Copyright (C) 2024  Greg Smith

Licensed under the Apache License, Version 2.0 (the "License");
you may not use this file except in compliance with the License.
You may obtain a copy of the License at

        http://www.apache.org/licenses/LICENSE-2.0

Unless required by applicable law or agreed to in writing, software
distributed under the License is distributed on an "AS IS" BASIS,
WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
See the License for the specific language governing permissions and
limitations under the License.

 Modified in 2026 for an unofficial version, see NOTICE
*/


#include <inttypes.h>
#include <string.h>
#include <stdlib.h>
#include "sdkconfig.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "freertos/event_groups.h"
#include "esp_check.h"
#include "esp_log.h"
#include "usb/usb_host.h"
#include "nvs_flash.h"
#include "esp_vfs.h"
#include "esp_vfs_fat.h"
#include "esp_ota_ops.h"
#include "sys/param.h"
#include "esp_mac.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "lwip/err.h"
#include "lwip/sys.h"
#include "lwip/sockets.h"
#include "lwip/ip_addr.h"
#include "json_parser.h"
#include "json_generator.h"
#include "mdns.h"
#include <esp_http_server.h>
#include "control.h"
#include "main.h"
#include "wifi_config.h"
#include "wifi_access.h"
#include "web_origin.h"
#include "web_extras.h"
#include "web_setlists.h"
#include "web_tones.h"
#include "midi_actions.h"
#include "utf8_text.h"
#include "firmware_update.h"
#include "esp_app_desc.h"
#include "usb_comms.h"
#include "task_priorities.h"
#include "tonex_params.h"
#include "usb_comms.h"
#include "usb_tonex_one.h"
#include "display.h"
#include "display_korean.h"

#define MAX_WS_MESSAGE                (32 * 1024)
#define WIFI_CONFIG_TASK_STACK_SIZE   (4 * 1024)

#define WIFI_SSID_MAX_LENGTH        32      // bytes, WPA2 limits
#define WIFI_PASSWORD_MIN_LENGTH    8
#define WIFI_PASSWORD_MAX_LENGTH    63
#define ESP_WIFI_CHANNEL        7
#define MAX_STA_CONN            2
#define WIFI_STA_MAXIMUM_RETRY  5
#define WIFI_STA_LATER_RETRY_MS 30000   // the router can start later than the board, or restart
#define WIFI_CONNECTED_BIT      BIT0
#define WIFI_FAIL_BIT           BIT1
#define MAX_TEMP_BUFFER         (20 * 1024)
#define MAX_TEXT_LENGTH         128
#define MAX_CONSECUTIVE_ERRORS  5
#define MAX_LOCATER_PACKET      200
#define LOCATER_PORT            12106
#define LOCATER_TIMER_MSEC      3000        // ticks
#define WIFI_STA_WAIT_MS        15000       // a router can take the connection, but never give an address
#define MAX_HOST_LENGTH         80

#ifndef CONFIG_HTTPD_MAX_CLIENTS
#define CONFIG_HTTPD_MAX_CLIENTS 16
#endif

static int s_retry_num = 0;
static int wifi_connect_status = 0;
static const char *TAG = "wifi_config";
static tWifiAccess access_point;
static httpd_handle_t http_server = NULL;
static httpd_config_t http_config = HTTPD_DEFAULT_CONFIG();
static EventGroupHandle_t s_wifi_event_group;
static uint8_t presetIndexes[MAX_SUPPORTED_PRESETS];

static esp_err_t ws_handler(httpd_req_t *req);
static esp_err_t embedded_files_handler(httpd_req_t *req);
static void wifi_kill_all(void);
static void wifi_build_config_json(void);

typedef struct
{
    httpd_handle_t hd;
    int fd;
} async_resp_arg;

typedef struct 
{    
    jparse_ctx_t jctx;
    json_gen_str_t jstr;
    httpd_ws_frame_t ws_rsp;
    char wifi_ssid[MAX_WIFI_SSID_PW];
    char wifi_password[MAX_WIFI_SSID_PW];
    char TempBuffer[MAX_TEMP_BUFFER];
} tWebConfigData;

typedef struct 
{
    int sock;
    int consecutive_errors;
    struct sockaddr_in broadcast_addr;
    esp_ip4_addr_t ip_address;
    char IP[20];
    char locater_packet[MAX_LOCATER_PACKET];
} tLocaterData;

static const httpd_uri_t embedded_uri = 
{
	.uri	  = "/*",
	.method   = HTTP_GET,
	.handler  = embedded_files_handler,
	.user_ctx = NULL
};

static esp_err_t check_origin(httpd_req_t* req)
{
    char origin[MAX_HOST_LENGTH];
    char host[MAX_HOST_LENGTH] = "";
    esp_err_t err = httpd_req_get_hdr_value_str(req, "Origin", origin, sizeof(origin));

    httpd_req_get_hdr_value_str(req, "Host", host, sizeof(host));
    // one that is too long is cut off, and doesn't fit the host then
    if (web_origin_is_allowed((err == ESP_ERR_NOT_FOUND) ? NULL : origin, host))
    {
        return ESP_OK;
    }
    ESP_LOGW(TAG, "Page of another site refused");
    httpd_resp_send_err(req, HTTPD_403_FORBIDDEN, NULL);
    return ESP_FAIL;
}

static const httpd_uri_t ws = {
    .uri        = "/ws",
    .method     = HTTP_GET,
    .handler    = ws_handler,
    .user_ctx   = NULL,
    .is_websocket = true,
    .handle_ws_control_frames = true,
    .ws_pre_handshake_cb = check_origin
};

// web page for config
extern const uint8_t index_html_start[] asm("_binary_index_html_start");
extern const uint8_t index_html_end[] asm("_binary_index_html_end");

static esp_err_t stop_webserver(void);
static void wifi_init_sta(void);
static tWebConfigData* pWebConfig;
static tLocaterData LocaterData;

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      none
* NOTES:       none
****************************************************************************/
static esp_err_t build_send_ws_response_packet(httpd_req_t *req, char* payload)
{
    esp_err_t ret;

    utf8_text_repair(payload);

    // clear anyt old data
    memset(&pWebConfig->ws_rsp, 0, sizeof(httpd_ws_frame_t));

    pWebConfig->ws_rsp.type = HTTPD_WS_TYPE_TEXT;
    pWebConfig->ws_rsp.payload = (uint8_t*)payload;
    pWebConfig->ws_rsp.len = strlen(payload);
    
    // send it
    ret = httpd_ws_send_frame(req, &pWebConfig->ws_rsp);
    if (ret != ESP_OK) 
    {
        ESP_LOGE(TAG, "httpd_ws_send_frame failed with %d", ret);
    }        

    return ret;
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      none
* NOTES:       none
****************************************************************************/
static void wifi_build_config_json(void)
{
    char str_val[64];

    // init generation of json response
    json_gen_str_start(&pWebConfig->jstr, pWebConfig->TempBuffer, MAX_TEMP_BUFFER, NULL, NULL);

    // start json object, adds {
    json_gen_start_object(&pWebConfig->jstr);

    // add response
    json_gen_obj_set_string(&pWebConfig->jstr, "CMD", "GETCONFIG");

    // add config
    json_gen_obj_set_int(&pWebConfig->jstr, "BT_MODE", control_get_config_item_int(CONFIG_ITEM_BT_MODE));
    json_gen_obj_set_int(&pWebConfig->jstr, "BT_CHOC_EN", control_get_config_item_int(CONFIG_ITEM_MV_CHOC_ENABLE));
    json_gen_obj_set_int(&pWebConfig->jstr, "BT_MD1_EN", control_get_config_item_int(CONFIG_ITEM_XV_MD1_ENABLE));
    json_gen_obj_set_int(&pWebConfig->jstr, "BT_CUST_EN", control_get_config_item_int(CONFIG_ITEM_CUSTOM_BT_ENABLE));

    control_get_config_item_string(CONFIG_ITEM_BT_CUSTOM_NAME, str_val);
    json_gen_obj_set_string(&pWebConfig->jstr, "BT_CUST_NAME", str_val);

    control_get_config_item_string(CONFIG_ITEM_BT_PERIPHERAL_NAME, str_val);
    json_gen_obj_set_string(&pWebConfig->jstr, "BT_PERIPH_NAME", str_val);

    json_gen_obj_set_int(&pWebConfig->jstr, "TOGGLE_BYPASS", control_get_config_item_int(CONFIG_ITEM_TOGGLE_BYPASS));
    json_gen_obj_set_int(&pWebConfig->jstr, "S_MIDI_EN", control_get_config_item_int(CONFIG_ITEM_MIDI_ENABLE));
    json_gen_obj_set_int(&pWebConfig->jstr, "S_MIDI_CH", control_get_config_item_int(CONFIG_ITEM_MIDI_CHANNEL));
    json_gen_obj_set_int(&pWebConfig->jstr, "MIDI_FEEDBACK", control_get_config_item_int(CONFIG_ITEM_MIDI_FEEDBACK_ENABLE));
#ifdef DIRECT_GPIO_SWITCHES
    json_gen_obj_set_int(&pWebConfig->jstr, "DIRECT_GPIO_SWITCHES", DIRECT_GPIO_SWITCHES);
#endif
    json_gen_obj_set_int(&pWebConfig->jstr, "FOOTSW_MODE", control_get_config_item_int(CONFIG_ITEM_FOOTSWITCH_MODE));
    json_gen_obj_set_int(&pWebConfig->jstr, "BT_MIDI_CC", control_get_config_item_int(CONFIG_ITEM_ENABLE_BT_MIDI_CC));
    json_gen_obj_set_int(&pWebConfig->jstr, "WIFI_MODE", control_get_config_item_int(CONFIG_ITEM_WIFI_MODE));
    json_gen_obj_set_int(&pWebConfig->jstr, "WIFI_POWER", control_get_config_item_int(CONFIG_ITEM_WIFI_TX_POWER));
    json_gen_obj_set_int(&pWebConfig->jstr, "SCREEN_ROT", control_get_config_item_int(CONFIG_ITEM_SCREEN_ROTATION));
    json_gen_obj_set_int(&pWebConfig->jstr, "LOOP_AROUND", control_get_config_item_int(CONFIG_ITEM_LOOP_AROUND));
    json_gen_obj_set_int(&pWebConfig->jstr, "PRESET_SLOT", control_get_config_item_int(CONFIG_ITEM_SAVE_PRESET_TO_SLOT));
    json_gen_obj_set_int(&pWebConfig->jstr, "HIGH_TCH_SNS", control_get_config_item_int(CONFIG_ITEM_ENABLE_HIGHER_TOUCH_SENS));
    json_gen_obj_set_int(&pWebConfig->jstr, "DISABLE_BPM", control_get_config_item_int(CONFIG_ITEM_DISABLE_BPM_FLASHER));
    json_gen_obj_set_int(&pWebConfig->jstr, "TONE_SYNC", control_get_config_item_int(CONFIG_ITEM_TONE_SYNC));

    control_get_config_item_string(CONFIG_ITEM_WIFI_SSID, str_val);
    json_gen_obj_set_string(&pWebConfig->jstr, "WIFI_SSID", str_val);

    control_get_config_item_string(CONFIG_ITEM_MDNS_NAME, str_val);
    json_gen_obj_set_string(&pWebConfig->jstr, "MDNS_NAME", str_val);

    json_gen_obj_set_int(&pWebConfig->jstr, "EXTFS_PS_LAYOUT", control_get_config_item_int(CONFIG_ITEM_EXT_FOOTSW_PRESET_LAYOUT));
    json_gen_obj_set_int(&pWebConfig->jstr, "SX1509_ADDR", control_get_config_item_int(CONFIG_ITEM_SX1509_ADDRESS));

    json_gen_obj_set_int(&pWebConfig->jstr, "EXTFS_ES1_SW", control_get_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT1_SW));
    json_gen_obj_set_int(&pWebConfig->jstr, "EXTFS_ES1_CC", control_get_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT1_CC));
    json_gen_obj_set_int(&pWebConfig->jstr, "EXTFS_ES1_V1", control_get_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT1_VAL1));
    json_gen_obj_set_int(&pWebConfig->jstr, "EXTFS_ES1_V2", control_get_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT1_VAL2));
    
    json_gen_obj_set_int(&pWebConfig->jstr, "EXTFS_ES2_SW", control_get_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT2_SW));
    json_gen_obj_set_int(&pWebConfig->jstr, "EXTFS_ES2_CC", control_get_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT2_CC));
    json_gen_obj_set_int(&pWebConfig->jstr, "EXTFS_ES2_V1", control_get_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT2_VAL1));
    json_gen_obj_set_int(&pWebConfig->jstr, "EXTFS_ES2_V2", control_get_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT2_VAL2));
    
    json_gen_obj_set_int(&pWebConfig->jstr, "EXTFS_ES3_SW", control_get_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT3_SW));
    json_gen_obj_set_int(&pWebConfig->jstr, "EXTFS_ES3_CC", control_get_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT3_CC));
    json_gen_obj_set_int(&pWebConfig->jstr, "EXTFS_ES3_V1", control_get_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT3_VAL1));
    json_gen_obj_set_int(&pWebConfig->jstr, "EXTFS_ES3_V2", control_get_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT3_VAL2));
    
    json_gen_obj_set_int(&pWebConfig->jstr, "EXTFS_ES4_SW", control_get_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT4_SW));
    json_gen_obj_set_int(&pWebConfig->jstr, "EXTFS_ES4_CC", control_get_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT4_CC));
    json_gen_obj_set_int(&pWebConfig->jstr, "EXTFS_ES4_V1", control_get_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT4_VAL1));
    json_gen_obj_set_int(&pWebConfig->jstr, "EXTFS_ES4_V2", control_get_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT4_VAL2));
    
    json_gen_obj_set_int(&pWebConfig->jstr, "EXTFS_ES5_SW", control_get_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT5_SW));    
    json_gen_obj_set_int(&pWebConfig->jstr, "EXTFS_ES5_CC", control_get_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT5_CC));
    json_gen_obj_set_int(&pWebConfig->jstr, "EXTFS_ES5_V1", control_get_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT5_VAL1));
    json_gen_obj_set_int(&pWebConfig->jstr, "EXTFS_ES5_V2", control_get_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT5_VAL2));
    
    json_gen_obj_set_int(&pWebConfig->jstr, "EXTFS_ES6_SW", control_get_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT6_SW));
    json_gen_obj_set_int(&pWebConfig->jstr, "EXTFS_ES6_CC", control_get_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT6_CC));
    json_gen_obj_set_int(&pWebConfig->jstr, "EXTFS_ES6_V1", control_get_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT6_VAL1));
    json_gen_obj_set_int(&pWebConfig->jstr, "EXTFS_ES6_V2", control_get_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT6_VAL2));

    json_gen_obj_set_int(&pWebConfig->jstr, "EXTFS_ES7_SW", control_get_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT7_SW));
    json_gen_obj_set_int(&pWebConfig->jstr, "EXTFS_ES7_CC", control_get_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT7_CC));
    json_gen_obj_set_int(&pWebConfig->jstr, "EXTFS_ES7_V1", control_get_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT7_VAL1));
    json_gen_obj_set_int(&pWebConfig->jstr, "EXTFS_ES7_V2", control_get_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT7_VAL2));

    json_gen_obj_set_int(&pWebConfig->jstr, "EXTFS_ES8_SW", control_get_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT8_SW));
    json_gen_obj_set_int(&pWebConfig->jstr, "EXTFS_ES8_CC", control_get_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT8_CC));
    json_gen_obj_set_int(&pWebConfig->jstr, "EXTFS_ES8_V1", control_get_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT8_VAL1));
    json_gen_obj_set_int(&pWebConfig->jstr, "EXTFS_ES8_V2", control_get_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT8_VAL2));

    json_gen_obj_set_int(&pWebConfig->jstr, "INTFS_ES1_SW", control_get_config_item_int(CONFIG_ITEM_INT_FOOTSW_EFFECT1_SW));
    json_gen_obj_set_int(&pWebConfig->jstr, "INTFS_ES1_CC", control_get_config_item_int(CONFIG_ITEM_INT_FOOTSW_EFFECT1_CC));
    json_gen_obj_set_int(&pWebConfig->jstr, "INTFS_ES1_V1", control_get_config_item_int(CONFIG_ITEM_INT_FOOTSW_EFFECT1_VAL1));
    json_gen_obj_set_int(&pWebConfig->jstr, "INTFS_ES1_V2", control_get_config_item_int(CONFIG_ITEM_INT_FOOTSW_EFFECT1_VAL2));

    json_gen_obj_set_int(&pWebConfig->jstr, "INTFS_ES2_SW", control_get_config_item_int(CONFIG_ITEM_INT_FOOTSW_EFFECT2_SW));
    json_gen_obj_set_int(&pWebConfig->jstr, "INTFS_ES2_CC", control_get_config_item_int(CONFIG_ITEM_INT_FOOTSW_EFFECT2_CC));
    json_gen_obj_set_int(&pWebConfig->jstr, "INTFS_ES2_V1", control_get_config_item_int(CONFIG_ITEM_INT_FOOTSW_EFFECT2_VAL1));
    json_gen_obj_set_int(&pWebConfig->jstr, "INTFS_ES2_V2", control_get_config_item_int(CONFIG_ITEM_INT_FOOTSW_EFFECT2_VAL2));

    json_gen_obj_set_int(&pWebConfig->jstr, "INTFS_ES3_SW", control_get_config_item_int(CONFIG_ITEM_INT_FOOTSW_EFFECT3_SW));
    json_gen_obj_set_int(&pWebConfig->jstr, "INTFS_ES3_CC", control_get_config_item_int(CONFIG_ITEM_INT_FOOTSW_EFFECT3_CC));
    json_gen_obj_set_int(&pWebConfig->jstr, "INTFS_ES3_V1", control_get_config_item_int(CONFIG_ITEM_INT_FOOTSW_EFFECT3_VAL1));
    json_gen_obj_set_int(&pWebConfig->jstr, "INTFS_ES3_V2", control_get_config_item_int(CONFIG_ITEM_INT_FOOTSW_EFFECT3_VAL2));

    json_gen_obj_set_int(&pWebConfig->jstr, "INTFS_ES4_SW", control_get_config_item_int(CONFIG_ITEM_INT_FOOTSW_EFFECT4_SW));
    json_gen_obj_set_int(&pWebConfig->jstr, "INTFS_ES4_CC", control_get_config_item_int(CONFIG_ITEM_INT_FOOTSW_EFFECT4_CC));
    json_gen_obj_set_int(&pWebConfig->jstr, "INTFS_ES4_V1", control_get_config_item_int(CONFIG_ITEM_INT_FOOTSW_EFFECT4_VAL1));
    json_gen_obj_set_int(&pWebConfig->jstr, "INTFS_ES4_V2", control_get_config_item_int(CONFIG_ITEM_INT_FOOTSW_EFFECT4_VAL2));

    json_gen_push_array(&pWebConfig->jstr, "PRESET_COLORS");
    for (uint8_t preset_index = 0; preset_index < usb_get_max_presets_for_connected_modeller(); preset_index++)
    {
        uint32_t preset_color;
        if (tonex_params_colors_get_color(preset_index, &preset_color) == ESP_OK)
        {
            char color[8];
            snprintf(color, 8, "#%06X", (unsigned int)preset_color);
            json_gen_arr_set_string(&pWebConfig->jstr, color);
        }
    }
    json_gen_pop_array(&pWebConfig->jstr);
    
    json_gen_push_array(&pWebConfig->jstr, "PRESET_ORDER");
    for (uint8_t index = 0; index < usb_get_max_presets_for_connected_modeller(); index++)
    {
        json_gen_arr_set_int(&pWebConfig->jstr, control_get_preset_order()[index]);
    }
    json_gen_pop_array(&pWebConfig->jstr);

    json_gen_push_array(&pWebConfig->jstr, "PC_MAP");
    for (uint8_t index = 0; index < MAX_PC_MAP; index++)
    {
        uint8_t map_val = control_get_pc_map()[index];

        if (!midi_action_is_valid(map_val) && (map_val > (usb_get_max_presets_for_connected_modeller() - usb_get_first_preset_index_for_connected_modeller())))
        {
            // clamp it
            map_val = usb_get_max_presets_for_connected_modeller() - usb_get_first_preset_index_for_connected_modeller();
        }
        json_gen_arr_set_int(&pWebConfig->jstr, map_val);
    }
    json_gen_pop_array(&pWebConfig->jstr);

    json_gen_obj_set_int(&pWebConfig->jstr, "LCDPAN_CLOCK", control_get_config_item_int(CONFIG_ITEM_INT_LCD_PANEL_PIXEL_CLOCK));
    json_gen_obj_set_int(&pWebConfig->jstr, "LCDPAN_PORCH", control_get_config_item_int(CONFIG_ITEM_INT_LCD_PANEL_PORCH));

    // add the }
    json_gen_end_object(&pWebConfig->jstr);

    // end generation
    json_gen_str_end(&pWebConfig->jstr);

    //debug ESP_LOGI(TAG, "Json: %s", pWebConfig->TempBuffer);
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      none
* NOTES:       none
****************************************************************************/
static void wifi_build_modeller_data_json(void)
{
    // init generation of json response
    json_gen_str_start(&pWebConfig->jstr, pWebConfig->TempBuffer, MAX_TEMP_BUFFER, NULL, NULL);

    // start json object, adds {
    json_gen_start_object(&pWebConfig->jstr);

    // add response
    json_gen_obj_set_string(&pWebConfig->jstr, "CMD", "GETMODELLERDATA");

    // set modeller values
    json_gen_obj_set_int(&pWebConfig->jstr, "MAX_PRESETS", usb_get_max_presets_for_connected_modeller());
    json_gen_obj_set_int(&pWebConfig->jstr, "START_PRESET", usb_get_first_preset_index_for_connected_modeller());

    // add the }
    json_gen_end_object(&pWebConfig->jstr);

    // end generation
    json_gen_str_end(&pWebConfig->jstr);

    //debug ESP_LOGI(TAG, "Json: %s", pWebConfig->TempBuffer);
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      none
* NOTES:       none
****************************************************************************/
static void wifi_build_is_sync_complete_json(void)
{
    // init generation of json response
    json_gen_str_start(&pWebConfig->jstr, pWebConfig->TempBuffer, MAX_TEMP_BUFFER, NULL, NULL);

    // start json object, adds {
    json_gen_start_object(&pWebConfig->jstr);

    // add response
    json_gen_obj_set_string(&pWebConfig->jstr, "CMD", "GETSYNCCOMPLETE");

    // set values
    json_gen_obj_set_int(&pWebConfig->jstr, "SYNC", control_get_sync_complete());

    // add the }
    json_gen_end_object(&pWebConfig->jstr);

    // end generation
    json_gen_str_end(&pWebConfig->jstr);

    //debug ESP_LOGI(TAG, "Json: %s", pWebConfig->TempBuffer);
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      none
* NOTES:       none
****************************************************************************/
static void wifi_build_preset_names_json(uint8_t* presetIndexes, uint8_t indexCount)
{
    // init generation of json response
    json_gen_str_start(&pWebConfig->jstr, pWebConfig->TempBuffer, MAX_TEMP_BUFFER, NULL, NULL);

    // start json object, adds {
    json_gen_start_object(&pWebConfig->jstr);

    // add response
    json_gen_obj_set_string(&pWebConfig->jstr, "CMD", "GETPRESETNAMES");

    // add preset details
    json_gen_push_object(&pWebConfig->jstr, "PRESET_NAMES");
    for (uint8_t i = 0; i < indexCount; i++)
    {
        uint8_t preset_index = presetIndexes[i];
        char preset_index_string[5];
        char name[MAX_PRESET_NAME_LENGTH];
        char text[MAX_PRESET_NAME_LENGTH + 8];

        control_get_preset_name(preset_index, name);
        snprintf(text, sizeof(text), "%u: %s", (unsigned)(preset_index + usb_get_first_preset_index_for_connected_modeller()), name);
        sprintf(preset_index_string, "%d", preset_index);
        json_gen_obj_set_string(&pWebConfig->jstr, preset_index_string, text);
    }
    json_gen_pop_object(&pWebConfig->jstr);

    // add the }
    json_gen_end_object(&pWebConfig->jstr);

    // end generation
    json_gen_str_end(&pWebConfig->jstr);

    //debug ESP_LOGI(TAG, "Json: %s", pWebConfig->TempBuffer);
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      
* NOTES:       
*****************************************************************************/
static size_t copy_wifi_field(uint8_t* dest, size_t dest_size, const char* text)
{
    // the WiFi driver allows full length fields, with no null terminator
    size_t length = strnlen(text, dest_size);

    memset((void*)dest, 0, dest_size);
    memcpy((void*)dest, (void*)text, length);

    return length;
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      
* NOTES:       
*****************************************************************************/
static bool is_wifi_config_valid(const char* ssid, const char* password)
{
    size_t ssid_length = strlen(ssid);
    size_t password_length = strlen(password);

    return (ssid_length >= 1) && (ssid_length <= WIFI_SSID_MAX_LENGTH)
        && (password_length >= WIFI_PASSWORD_MIN_LENGTH) && (password_length <= WIFI_PASSWORD_MAX_LENGTH);
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      
* NOTES:       
*****************************************************************************/
static bool read_wifi_password(char* password, size_t size)
{
    int length = 0;

    // the page never gets the current password, so it sends nothing when that doesn't change
    if ((json_obj_get_strlen(&pWebConfig->jctx, "WIFI_PW", &length) != OS_SUCCESS) || (length == 0))
    {
        control_get_config_item_string(CONFIG_ITEM_WIFI_PASSWORD, password);
        return true;
    }

    return json_obj_get_string(&pWebConfig->jctx, "WIFI_PW", password, size) == OS_SUCCESS;
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      
* NOTES:       
*****************************************************************************/
static bool read_json_index_array(uint8_t* dest, int count, int limit)
{
    // reads from the array that is currently open in the JSON parser. All values must be 0 to limit - 1
    for (int i = 0; i < count; i++)
    {
        int value;

        if ((json_arr_get_int(&pWebConfig->jctx, i, &value) != OS_SUCCESS) || (value < 0) || (value >= limit))
        {
            ESP_LOGW(TAG, "Invalid array value at index %d", i);
            return false;
        }

        dest[i] = (uint8_t)value;
    }

    return true;
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      none
* NOTES:       none
****************************************************************************/
static esp_err_t ws_handler(httpd_req_t *req)
{
    httpd_ws_frame_t ws_pkt;
    uint8_t* buf = NULL;
    char str_val[64];
    int int_val;

    if (req->method == HTTP_GET) 
    {
        ESP_LOGI(TAG, "Handshake done, the new connection was opened");
        return ESP_OK;
    }

    memset(&ws_pkt, 0, sizeof(httpd_ws_frame_t));
    
    // Set max_len = 0 to get the frame len 
    esp_err_t ret = httpd_ws_recv_frame(req, &ws_pkt, 0);
    if (ret != ESP_OK) 
    {
        ESP_LOGE(TAG, "httpd_ws_recv_frame failed to get frame len with %d", ret);
        return ret;
    }
    
    //debug ESP_LOGI(TAG, "frame len is %d", ws_pkt.len);
    if (ws_pkt.len > MAX_WS_MESSAGE)
    {
        ESP_LOGE(TAG, "Message too long: %u", (unsigned int)ws_pkt.len);
        return ESP_ERR_INVALID_SIZE;
    }
    if (ws_pkt.len) 
    {
        // ws_pkt.len + 1 is for NULL termination as we are expecting a string 
        buf = heap_caps_malloc(ws_pkt.len + 1, MALLOC_CAP_SPIRAM);
        if (buf == NULL) 
        {
            ESP_LOGE(TAG, "Failed to calloc memory for buf");
            heap_caps_print_heap_info(MALLOC_CAP_SPIRAM);
            return ESP_ERR_NO_MEM;
        }
        memset((void*)buf, 0, ws_pkt.len + 1);
        
        ws_pkt.payload = buf;
        
        // Set max_len = ws_pkt.len to get the frame payload
        ret = httpd_ws_recv_frame(req, &ws_pkt, ws_pkt.len);
        if (ret != ESP_OK) 
        {
            ESP_LOGE(TAG, "httpd_ws_recv_frame failed with %d", ret);
            free(buf);
            return ret;
        }
        
        //ESP_LOGI(TAG, "Got ws packet with message: %s", ws_pkt.payload);

        if (ws_pkt.type == HTTPD_WS_TYPE_CLOSE)
        {
            // Response CLOSE packet with no payload to peer
            ESP_LOGI(TAG, "Client Close");

            ws_pkt.len = 0;
            ws_pkt.payload = NULL;

            ret = httpd_ws_send_frame(req, &ws_pkt);
        }
        else if (ws_pkt.type == HTTPD_WS_TYPE_TEXT)
        {
            // parse the json command        
            //debug ESP_LOGI(TAG, "%s", ws_pkt.payload);

            if (json_parse_start(&pWebConfig->jctx, (const char*)ws_pkt.payload, strlen((const char*)ws_pkt.payload)) == OS_SUCCESS)
            {
                // get the command
                if (json_obj_get_string(&pWebConfig->jctx, "CMD", str_val, sizeof(str_val)) == OS_SUCCESS)
                {
                    //debug ESP_LOGI(TAG, "WS got command %s", str_val);

                    if (strcmp(str_val, "GETCONFIG") == 0)
                    {
                        // send current config
                        ESP_LOGI(TAG, "Config request");

                        // build response
                        wifi_build_config_json();
                        
                        // build packet and send
                        build_send_ws_response_packet(req, pWebConfig->TempBuffer);
                    }
                    else if (strcmp(str_val, "GETEXTRAS") == 0)
                    {
                        ESP_LOGI(TAG, "Extras request");

                        json_gen_str_start(&pWebConfig->jstr, pWebConfig->TempBuffer, MAX_TEMP_BUFFER, NULL, NULL);
                        web_extras_build_json(&pWebConfig->jstr);
                        json_gen_str_end(&pWebConfig->jstr);

                        build_send_ws_response_packet(req, pWebConfig->TempBuffer);
                    }
                    else if (strcmp(str_val, "GETEVENTS") == 0)
                    {
                        json_gen_str_start(&pWebConfig->jstr, pWebConfig->TempBuffer, MAX_TEMP_BUFFER, NULL, NULL);
                        web_extras_build_events_json(&pWebConfig->jstr);
                        json_gen_str_end(&pWebConfig->jstr);

                        build_send_ws_response_packet(req, pWebConfig->TempBuffer);
                    }
                    else if (strcmp(str_val, "SETEXTRAS") == 0)
                    {
                        ESP_LOGI(TAG, "Extras set");

                        if (!web_extras_apply(&pWebConfig->jctx))
                        {
                            ESP_LOGW(TAG, "Extras incomplete");
                        }
                    }
                    else if (strcmp(str_val, "GETSETLISTS") == 0)
                    {
                        json_gen_str_start(&pWebConfig->jstr, pWebConfig->TempBuffer, MAX_TEMP_BUFFER, NULL, NULL);
                        web_setlists_build_json(&pWebConfig->jstr);
                        json_gen_str_end(&pWebConfig->jstr);

                        build_send_ws_response_packet(req, pWebConfig->TempBuffer);
                    }
                    else if (strcmp(str_val, "SETSETLIST") == 0)
                    {
                        if (!web_setlists_apply(&pWebConfig->jctx))
                        {
                            ESP_LOGW(TAG, "Setlist refused");
                        }
                    }
                    else if (strcmp(str_val, "BACKUPTONES") == 0)
                    {
                        usb_request_tone_backup();
                    }
                    else if (strcmp(str_val, "GETTONESTATE") == 0)
                    {
                        json_gen_str_start(&pWebConfig->jstr, pWebConfig->TempBuffer, MAX_TEMP_BUFFER, NULL, NULL);
                        web_tones_build_state_json(&pWebConfig->jstr);
                        json_gen_str_end(&pWebConfig->jstr);

                        build_send_ws_response_packet(req, pWebConfig->TempBuffer);
                    }
                    else if (strcmp(str_val, "GETTONES") == 0)
                    {
                        json_gen_str_start(&pWebConfig->jstr, pWebConfig->TempBuffer, MAX_TEMP_BUFFER, NULL, NULL);
                        web_tones_build_json(&pWebConfig->jstr, &pWebConfig->jctx);
                        json_gen_str_end(&pWebConfig->jstr);

                        build_send_ws_response_packet(req, pWebConfig->TempBuffer);
                    }
                    else if (strcmp(str_val, "SETTONES") == 0)
                    {
                        bool is_good = web_tones_apply(&pWebConfig->jctx);

                        json_gen_str_start(&pWebConfig->jstr, pWebConfig->TempBuffer, MAX_TEMP_BUFFER, NULL, NULL);
                        web_tones_build_reply_json(&pWebConfig->jstr, "SETTONES", is_good);
                        json_gen_str_end(&pWebConfig->jstr);

                        build_send_ws_response_packet(req, pWebConfig->TempBuffer);
                    }
                    else if (strcmp(str_val, "SAVETONES") == 0)
                    {
                        control_request_save_tone_file();
                    }
                    else if (strcmp(str_val, "SETNOTE") == 0)
                    {
                        if (!web_extras_set_note(&pWebConfig->jctx))
                        {
                            ESP_LOGW(TAG, "Note refused");
                        }
                    }
                    else if (strcmp(str_val, "GETMODELLERDATA") == 0)
                    {
                        // send current preset details
                        ESP_LOGI(TAG, "Modeller data request");

                        // build json response
                        wifi_build_modeller_data_json();
                        
                        // build packet and send
                        build_send_ws_response_packet(req, pWebConfig->TempBuffer);
                    }
                    else if (strcmp(str_val, "GETSYNCCOMPLETE") == 0)
                    {
                        // send current sync status
                        ESP_LOGI(TAG, "is Sync request");

                        // build json response
                        wifi_build_is_sync_complete_json();
                        
                        // build packet and send
                        build_send_ws_response_packet(req, pWebConfig->TempBuffer);
                    }
                    else if (strcmp(str_val, "GETPRESETNAMES") == 0)
                    {
                        // send current preset details
                        ESP_LOGI(TAG, "Preset names request");

                        // build json response
                        uint8_t max_presets = usb_get_max_presets_for_connected_modeller();
                        
                        for (uint8_t loop = 0; loop < max_presets; loop++)
                        {
                            presetIndexes[loop] = loop;
                        }
                        wifi_build_preset_names_json(presetIndexes, max_presets);
                        
                        // build packet and send
                        build_send_ws_response_packet(req, pWebConfig->TempBuffer);
                    }
                    else if (strcmp(str_val, "SETCONFIG") == 0)
                    {
                        // set config
                        ESP_LOGI(TAG, "Config Set");

                        if (json_obj_get_int(&pWebConfig->jctx, "S_MIDI_EN", &int_val) == OS_SUCCESS)
                        {
                            control_set_config_item_int(CONFIG_ITEM_MIDI_ENABLE, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "S_MIDI_CH", &int_val) == OS_SUCCESS)
                        {
                            control_set_config_item_int(CONFIG_ITEM_MIDI_CHANNEL, int_val);        
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "MIDI_FEEDBACK", &int_val) == OS_SUCCESS)
                        {
                            control_set_config_item_int(CONFIG_ITEM_MIDI_FEEDBACK_ENABLE, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "TOGGLE_BYPASS", &int_val) == OS_SUCCESS)
                        {
                            control_set_config_item_int(CONFIG_ITEM_TOGGLE_BYPASS, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "LOOP_AROUND", &int_val) == OS_SUCCESS)
                        {
                            control_set_config_item_int(CONFIG_ITEM_LOOP_AROUND, int_val);
                        }
                        
                        if (json_obj_get_int(&pWebConfig->jctx, "BT_MODE", &int_val) == OS_SUCCESS)
                        {
                            control_set_config_item_int(CONFIG_ITEM_BT_MODE, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "BT_CHOC_EN", &int_val) == OS_SUCCESS)
                        {
                            control_set_config_item_int(CONFIG_ITEM_MV_CHOC_ENABLE, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "BT_MD1_EN", &int_val) == OS_SUCCESS)
                        {
                            control_set_config_item_int(CONFIG_ITEM_XV_MD1_ENABLE, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "BT_CUST_EN", &int_val) == OS_SUCCESS)
                        {
                            control_set_config_item_int(CONFIG_ITEM_CUSTOM_BT_ENABLE, int_val);
                        }
                        
                        if (json_obj_get_string(&pWebConfig->jctx, "BT_CUST_NAME", str_val, sizeof(str_val)) == OS_SUCCESS)
                        {
                            control_set_config_item_string(CONFIG_ITEM_BT_CUSTOM_NAME, str_val);
                        }

                        if (json_obj_get_string(&pWebConfig->jctx, "BT_PERIPH_NAME", str_val, sizeof(str_val)) == OS_SUCCESS)
                        {
                            control_set_config_item_string(CONFIG_ITEM_BT_PERIPHERAL_NAME, str_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "BT_MIDI_CC", &int_val) == OS_SUCCESS)
                        {
                            control_set_config_item_int(CONFIG_ITEM_ENABLE_BT_MIDI_CC, int_val);
                        }
                        
                        if (json_obj_get_int(&pWebConfig->jctx, "FOOTSW_MODE", &int_val) == OS_SUCCESS)
                        {
                            control_set_config_item_int(CONFIG_ITEM_FOOTSWITCH_MODE, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "SCREEN_ROT", &int_val) == OS_SUCCESS)
                        {
                            control_set_config_item_int(CONFIG_ITEM_SCREEN_ROTATION, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "PRESET_SLOT", &int_val) == OS_SUCCESS)
                        {
                            control_set_config_item_int(CONFIG_ITEM_SAVE_PRESET_TO_SLOT, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "HIGH_TCH_SNS", &int_val) == OS_SUCCESS)
                        {
                            control_set_config_item_int(CONFIG_ITEM_ENABLE_HIGHER_TOUCH_SENS, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "DISABLE_BPM", &int_val) == OS_SUCCESS)
                        {
                            control_set_config_item_int(CONFIG_ITEM_DISABLE_BPM_FLASHER, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "TONE_SYNC", &int_val) == OS_SUCCESS)
                        {
                            control_set_config_item_int(CONFIG_ITEM_TONE_SYNC, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "EXTFS_PS_LAYOUT", &int_val) == OS_SUCCESS)
                        {
                            control_set_config_item_int(CONFIG_ITEM_EXT_FOOTSW_PRESET_LAYOUT, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "SX1509_ADDR", &int_val) == OS_SUCCESS)
                        {
                            control_set_config_item_int(CONFIG_ITEM_SX1509_ADDRESS, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "EXTFS_ES1_SW", &int_val) == OS_SUCCESS) 
                        {
                            control_set_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT1_SW, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "EXTFS_ES1_CC", &int_val) == OS_SUCCESS) 
                        {
                            control_set_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT1_CC, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "EXTFS_ES1_V1", &int_val) == OS_SUCCESS) 
                        {
                            control_set_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT1_VAL1, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "EXTFS_ES1_V2", &int_val) == OS_SUCCESS) 
                        {
                            control_set_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT1_VAL2, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "EXTFS_ES2_SW", &int_val) == OS_SUCCESS) 
                        {
                            control_set_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT2_SW, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx,  "EXTFS_ES2_CC", &int_val) == OS_SUCCESS)
                        {
                            control_set_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT2_CC, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "EXTFS_ES2_V1", &int_val) == OS_SUCCESS) 
                        {
                            control_set_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT2_VAL1, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "EXTFS_ES2_V2", &int_val) == OS_SUCCESS) 
                        {
                            control_set_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT2_VAL2, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "EXTFS_ES3_SW", &int_val) == OS_SUCCESS) 
                        {
                            control_set_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT3_SW, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "EXTFS_ES3_CC", &int_val) == OS_SUCCESS) 
                        {
                            control_set_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT3_CC, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "EXTFS_ES3_V1", &int_val) == OS_SUCCESS) 
                        {
                            control_set_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT3_VAL1, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "EXTFS_ES3_V2", &int_val) == OS_SUCCESS) 
                        {
                            control_set_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT3_VAL2, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "EXTFS_ES4_SW", &int_val) == OS_SUCCESS) 
                        {
                            control_set_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT4_SW, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "EXTFS_ES4_CC", &int_val) == OS_SUCCESS) 
                        {
                            control_set_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT4_CC, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "EXTFS_ES4_V1", &int_val) == OS_SUCCESS) 
                        {
                            control_set_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT4_VAL1, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "EXTFS_ES4_V2", &int_val) == OS_SUCCESS) 
                        {
                            control_set_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT4_VAL2, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "EXTFS_ES5_SW", &int_val) == OS_SUCCESS) 
                        {
                            control_set_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT5_SW, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "EXTFS_ES5_CC", &int_val) == OS_SUCCESS) 
                        {
                            control_set_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT5_CC, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "EXTFS_ES5_V1", &int_val) == OS_SUCCESS) 
                        {
                            control_set_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT5_VAL1, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "EXTFS_ES5_V2", &int_val) == OS_SUCCESS) 
                        {
                            control_set_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT5_VAL2, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "EXTFS_ES6_SW", &int_val) == OS_SUCCESS) 
                        {
                            control_set_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT6_SW, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "EXTFS_ES6_CC", &int_val) == OS_SUCCESS) 
                        {
                            control_set_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT6_CC, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "EXTFS_ES6_V1", &int_val) == OS_SUCCESS) 
                        {
                            control_set_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT6_VAL1, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "EXTFS_ES6_V2", &int_val) == OS_SUCCESS) 
                        {
                            control_set_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT6_VAL2, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "EXTFS_ES7_SW", &int_val) == OS_SUCCESS) 
                        {
                            control_set_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT7_SW, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "EXTFS_ES7_CC", &int_val) == OS_SUCCESS) 
                        {
                            control_set_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT7_CC, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "EXTFS_ES7_V1", &int_val) == OS_SUCCESS) 
                        {
                            control_set_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT7_VAL1, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "EXTFS_ES7_V2", &int_val) == OS_SUCCESS) 
                        {
                            control_set_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT7_VAL2, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "EXTFS_ES8_SW", &int_val) == OS_SUCCESS) 
                        {
                            control_set_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT8_SW, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "EXTFS_ES8_CC", &int_val) == OS_SUCCESS) 
                        {
                            control_set_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT8_CC, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "EXTFS_ES8_V1", &int_val) == OS_SUCCESS) 
                        {
                            control_set_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT8_VAL1, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "EXTFS_ES8_V2", &int_val) == OS_SUCCESS) 
                        {
                            control_set_config_item_int(CONFIG_ITEM_EXT_FOOTSW_EFFECT8_VAL2, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "INTFS_ES1_SW", &int_val) == OS_SUCCESS) 
                        {
                            control_set_config_item_int(CONFIG_ITEM_INT_FOOTSW_EFFECT1_SW, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "INTFS_ES1_CC", &int_val) == OS_SUCCESS) 
                        {
                            control_set_config_item_int(CONFIG_ITEM_INT_FOOTSW_EFFECT1_CC, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "INTFS_ES1_V1", &int_val) == OS_SUCCESS) 
                        {
                            control_set_config_item_int(CONFIG_ITEM_INT_FOOTSW_EFFECT1_VAL1, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "INTFS_ES1_V2", &int_val) == OS_SUCCESS) 
                        {
                            control_set_config_item_int(CONFIG_ITEM_INT_FOOTSW_EFFECT1_VAL2, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "INTFS_ES2_SW", &int_val) == OS_SUCCESS) 
                        {
                            control_set_config_item_int(CONFIG_ITEM_INT_FOOTSW_EFFECT2_SW, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "INTFS_ES2_CC", &int_val) == OS_SUCCESS) 
                        {
                            control_set_config_item_int(CONFIG_ITEM_INT_FOOTSW_EFFECT2_CC, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "INTFS_ES2_V1", &int_val) == OS_SUCCESS) 
                        {
                            control_set_config_item_int(CONFIG_ITEM_INT_FOOTSW_EFFECT2_VAL1, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "INTFS_ES2_V2", &int_val) == OS_SUCCESS) 
                        {
                            control_set_config_item_int(CONFIG_ITEM_INT_FOOTSW_EFFECT2_VAL2, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "INTFS_ES3_SW", &int_val) == OS_SUCCESS) 
                        {
                            control_set_config_item_int(CONFIG_ITEM_INT_FOOTSW_EFFECT3_SW, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "INTFS_ES3_CC", &int_val) == OS_SUCCESS) 
                        {
                            control_set_config_item_int(CONFIG_ITEM_INT_FOOTSW_EFFECT3_CC, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "INTFS_ES3_V1", &int_val) == OS_SUCCESS) 
                        {
                            control_set_config_item_int(CONFIG_ITEM_INT_FOOTSW_EFFECT3_VAL1, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "INTFS_ES3_V2", &int_val) == OS_SUCCESS) 
                        {
                            control_set_config_item_int(CONFIG_ITEM_INT_FOOTSW_EFFECT3_VAL2, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "INTFS_ES4_SW", &int_val) == OS_SUCCESS) 
                        {
                            control_set_config_item_int(CONFIG_ITEM_INT_FOOTSW_EFFECT4_SW, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "INTFS_ES4_CC", &int_val) == OS_SUCCESS) 
                        {
                            control_set_config_item_int(CONFIG_ITEM_INT_FOOTSW_EFFECT4_CC, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "INTFS_ES4_V1", &int_val) == OS_SUCCESS) 
                        {
                            control_set_config_item_int(CONFIG_ITEM_INT_FOOTSW_EFFECT4_VAL1, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "INTFS_ES4_V2", &int_val) == OS_SUCCESS) 
                        {
                            control_set_config_item_int(CONFIG_ITEM_INT_FOOTSW_EFFECT4_VAL2, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "LCDPAN_CLOCK", &int_val) == OS_SUCCESS) 
                        {
                            control_set_config_item_int(CONFIG_ITEM_INT_LCD_PANEL_PIXEL_CLOCK, int_val);
                        }

                        if (json_obj_get_int(&pWebConfig->jctx, "LCDPAN_PORCH", &int_val) == OS_SUCCESS) 
                        {
                            control_set_config_item_int(CONFIG_ITEM_INT_LCD_PANEL_PORCH, int_val);
                        }

                        vTaskDelay(pdMS_TO_TICKS(250));

                        // save it and reboot after
                        control_save_user_data(1);
                    }
                    else if (strcmp(str_val, "SETWIFI") == 0)
                    {
                        // set config
                        ESP_LOGI(TAG, "WiFi Set");

                        char ssid[MAX_WIFI_SSID_PW];
                        char password[MAX_WIFI_SSID_PW];

                        // a bad name or password would stop WiFi from starting after the reboot
                        if ((json_obj_get_string(&pWebConfig->jctx, "WIFI_SSID", ssid, sizeof(ssid)) != OS_SUCCESS)
                          || !read_wifi_password(password, sizeof(password))
                          || !is_wifi_config_valid(ssid, password))
                        {
                            ESP_LOGW(TAG, "WiFi config rejected");
                        }
                        else
                        {
                            if (json_obj_get_int(&pWebConfig->jctx, "WIFI_MODE", &int_val) == OS_SUCCESS)
                            {
                                control_set_config_item_int(CONFIG_ITEM_WIFI_MODE, int_val);
                            }

                            control_set_config_item_string(CONFIG_ITEM_WIFI_SSID, ssid);
                            control_set_config_item_string(CONFIG_ITEM_WIFI_PASSWORD, password);

                            if (json_obj_get_int(&pWebConfig->jctx, "WIFI_POWER", &int_val) == OS_SUCCESS)
                            {
                                control_set_config_item_int(CONFIG_ITEM_WIFI_TX_POWER, int_val);
                            }

                            if (json_obj_get_string(&pWebConfig->jctx, "MDNS_NAME", str_val, sizeof(str_val)) == OS_SUCCESS)
                            {
                                control_set_config_item_string(CONFIG_ITEM_MDNS_NAME, str_val);
                            }

                            vTaskDelay(pdMS_TO_TICKS(250));

                            // save it and reboot after
                            control_save_user_data(1);
                        }
                    }                
                    else if (strcmp(str_val, "RESETCONFIG") == 0)
                    {
                        ESP_LOGI(TAG, "Config Reset");

                        if (json_obj_get_int(&pWebConfig->jctx, "GROUPS", &int_val) == OS_SUCCESS)
                        {
                            // validates the groups, then resets and reboots
                            control_request_config_reset((uint32_t)int_val);
                        }
                    }
                    else if (strcmp(str_val, "SETPRESETORDER") == 0)
                    {
                        // set preset
                        ESP_LOGI(TAG, "Preset Order Set");

                        int preset_order_count;

                        if (json_obj_get_array(&pWebConfig->jctx, "PRESET_ORDER", &preset_order_count) == OS_SUCCESS)
                        {
                            if (preset_order_count == usb_get_max_presets_for_connected_modeller())
                            {
                                uint8_t preset_order[MAX_SUPPORTED_PRESETS];

                                if (read_json_index_array(preset_order, preset_order_count, preset_order_count))
                                {
                                    control_set_preset_order(preset_order);
                                    control_save_user_data(0);
                                }
                            }
                        }
                    } 
                    else if (strcmp(str_val, "SETPCMAP") == 0)
                    {
                        ESP_LOGI(TAG, "PC map set");

                        int map_count;

                        if (json_obj_get_array(&pWebConfig->jctx, "MAP", &map_count) == OS_SUCCESS)
                        {
                            uint8_t pc_map_vals[MAX_PC_MAP];

                            if ((map_count == MAX_PC_MAP) && web_extras_read_pc_map(&pWebConfig->jctx, pc_map_vals, usb_get_max_presets_for_connected_modeller()))
                            {
                                control_set_pc_map(pc_map_vals);
                                control_save_user_data(0);
                            }
                            else
                            {
                                ESP_LOGW(TAG, "PC map rejected, %d entries", map_count);
                            }
                        }
                    }
                }

                json_parse_end(&pWebConfig->jctx);
            }
        }

        free(buf);
    }    
    
    return ret;
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      none
* NOTES:       The build compresses the web files, see web/compress.cmake
****************************************************************************/
static esp_err_t send_compressed_file(httpd_req_t *req, const char* start, uint32_t length)
{
    // new with each firmware, so the browser never mixes files of two versions
    char tag[20];
    char known_tag[20] = "";

    snprintf(tag, sizeof(tag), "\"%.16s\"", esp_app_get_elf_sha256_str());
    httpd_resp_set_hdr(req, "ETag", tag);
    if ((httpd_req_get_hdr_value_str(req, "If-None-Match", known_tag, sizeof(known_tag)) == ESP_OK) && (strcmp(tag, known_tag) == 0))
    {
        httpd_resp_set_status(req, "304 Not Modified");
        return httpd_resp_send(req, NULL, 0);
    }

    httpd_resp_set_hdr(req, "Content-Encoding", "gzip");

    return httpd_resp_send(req, start, length);
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      none
* NOTES:       none
****************************************************************************/
static esp_err_t embedded_files_handler(httpd_req_t *req)
{
    // req->uri always contains the full requested path, e.g. "/script.js"
    const char *requested = req->uri;

    // Remove leading '/' so we can compare with the embedded symbol names
    if (requested[0] == '/')
    {
        requested++;
    }

    // check the file requested
    if (strcmp(requested, "index.html") == 0 || strcmp(requested, "") == 0) 
    {
        extern const unsigned char web_index_html_start[]   asm("_binary_index_html_start");
        extern const unsigned char web_index_html_end[]     asm("_binary_index_html_end");
        httpd_resp_set_type(req, "text/html");
        httpd_resp_set_hdr(req, "Cache-Control", "no-cache");
        return send_compressed_file(req, 
                               (const char*)web_index_html_start,
                               web_index_html_end - web_index_html_start);
    }
    else if (strcmp(requested, "favicon.ico") == 0) 
    {
        extern const unsigned char web_favicon_ico_start[] asm("_binary_favicon_ico_start");
        extern const unsigned char web_favicon_ico_end[]   asm("_binary_favicon_ico_end");
        httpd_resp_set_type(req, "image/x-icon");
        httpd_resp_set_hdr(req, "Cache-Control", "public, max-age=604800");
        return send_compressed_file(req, (const char*)web_favicon_ico_start, web_favicon_ico_end - web_favicon_ico_start);
    }
    else if (strcmp(requested, "footswitch.js") == 0) 
    {
        extern const unsigned char web_footswitch_js_start[] asm("_binary_footswitch_js_start");
        extern const unsigned char web_footswitch_js_end[]   asm("_binary_footswitch_js_end");
        httpd_resp_set_type(req, "application/javascript");
        httpd_resp_set_hdr(req, "Cache-Control", "public, max-age=604800");
        return send_compressed_file(req, (const char*)web_footswitch_js_start, web_footswitch_js_end - web_footswitch_js_start);
    }
    else if (strcmp(requested, "language.js") == 0)
    {
        extern const unsigned char web_language_js_start[] asm("_binary_language_js_start");
        extern const unsigned char web_language_js_end[]   asm("_binary_language_js_end");
        httpd_resp_set_type(req, "application/javascript");
        httpd_resp_set_hdr(req, "Cache-Control", "public, max-age=604800");
        return send_compressed_file(req, (const char*)web_language_js_start, web_language_js_end - web_language_js_start);
    }
    else if (strcmp(requested, "setlists.js") == 0) 
    {
        extern const unsigned char web_setlists_js_start[] asm("_binary_setlists_js_start");
        extern const unsigned char web_setlists_js_end[]   asm("_binary_setlists_js_end");
        httpd_resp_set_type(req, "application/javascript");
        httpd_resp_set_hdr(req, "Cache-Control", "public, max-age=604800");
        return send_compressed_file(req, (const char*)web_setlists_js_start, web_setlists_js_end - web_setlists_js_start);
    }
    else if (strcmp(requested, "tones.js") == 0) 
    {
        extern const unsigned char web_tones_js_start[] asm("_binary_tones_js_start");
        extern const unsigned char web_tones_js_end[]   asm("_binary_tones_js_end");
        httpd_resp_set_type(req, "application/javascript");
        httpd_resp_set_hdr(req, "Cache-Control", "public, max-age=604800");
        return send_compressed_file(req, (const char*)web_tones_js_start, web_tones_js_end - web_tones_js_start);
    }
    else if (strcmp(requested, "presets.js") == 0) 
    {
        extern const unsigned char web_presets_js_start[] asm("_binary_presets_js_start");
        extern const unsigned char web_presets_js_end[]   asm("_binary_presets_js_end");
        httpd_resp_set_type(req, "application/javascript");
        httpd_resp_set_hdr(req, "Cache-Control", "public, max-age=604800");
        return send_compressed_file(req, (const char*)web_presets_js_start, web_presets_js_end - web_presets_js_start);
    }
    else if (strcmp(requested, "events.js") == 0) 
    {
        extern const unsigned char web_events_js_start[] asm("_binary_events_js_start");
        extern const unsigned char web_events_js_end[]   asm("_binary_events_js_end");
        httpd_resp_set_type(req, "application/javascript");
        httpd_resp_set_hdr(req, "Cache-Control", "public, max-age=604800");
        return send_compressed_file(req, (const char*)web_events_js_start, web_events_js_end - web_events_js_start);
    }
    else if (strcmp(requested, "index.css") == 0) 
    {
        extern const unsigned char web_index_css_start[] asm("_binary_index_css_start");
        extern const unsigned char web_index_css_end[]   asm("_binary_index_css_end");
        httpd_resp_set_type(req, "text/css");
        httpd_resp_set_hdr(req, "Cache-Control", "no-cache");
        return send_compressed_file(req, (const char*)web_index_css_start, web_index_css_end - web_index_css_start);
    }
    else if (strcmp(requested, "backup.js") == 0) 
    {
        extern const unsigned char web_backup_js_start[] asm("_binary_backup_js_start");
        extern const unsigned char web_backup_js_end[]   asm("_binary_backup_js_end");
        httpd_resp_set_type(req, "application/javascript");
        httpd_resp_set_hdr(req, "Cache-Control", "no-cache");
        return send_compressed_file(req, (const char*)web_backup_js_start, web_backup_js_end - web_backup_js_start);
    }
    else if (strcmp(requested, "update.js") == 0) 
    {
        extern const unsigned char web_update_js_start[] asm("_binary_update_js_start");
        extern const unsigned char web_update_js_end[]   asm("_binary_update_js_end");
        httpd_resp_set_type(req, "application/javascript");
        httpd_resp_set_hdr(req, "Cache-Control", "no-cache");
        return send_compressed_file(req, (const char*)web_update_js_start, web_update_js_end - web_update_js_start);
    }
    else if (strcmp(requested, "midi_functions.js") == 0) 
    {
        extern const unsigned char web_midi_functions_js_start[] asm("_binary_midi_functions_js_start");
        extern const unsigned char web_midi_functions_js_end[]   asm("_binary_midi_functions_js_end");
        httpd_resp_set_type(req, "application/javascript");
        httpd_resp_set_hdr(req, "Cache-Control", "no-cache");
        return send_compressed_file(req, (const char*)web_midi_functions_js_start, web_midi_functions_js_end - web_midi_functions_js_start);
    }
    else if (strcmp(requested, "script.js") == 0) 
    {
        extern const unsigned char web_script_js_start[] asm("_binary_script_js_start");
        extern const unsigned char web_script_js_end[]   asm("_binary_script_js_end");
        httpd_resp_set_type(req, "application/javascript");
        httpd_resp_set_hdr(req, "Cache-Control", "no-cache");
        return send_compressed_file(req, (const char*)web_script_js_start, web_script_js_end - web_script_js_start);
    }

    // Not found
    httpd_resp_send_404(req);
    return ESP_OK;
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      none
* NOTES:       none
****************************************************************************/
static esp_err_t stop_webserver(void)
{
    // Stop the httpd server
    if (http_server != NULL)
    {
        httpd_stop(http_server);
        http_server = NULL;
    }

    return ESP_OK;
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      none
* NOTES:       none
****************************************************************************/
static esp_err_t http_server_init(void)
{
    ESP_LOGI(TAG, "Http server init");
    
    // set config
    http_config.task_priority      = tskIDLE_PRIORITY + 1;
    http_config.core_id            = 0;
    http_config.stack_size         = (5 * 1024);      // checking a new firmware needs more than the pages
    http_config.server_port        = 80;
    http_config.ctrl_port          = 32768;
    http_config.max_open_sockets   = 6;
    http_config.max_uri_handlers   = 2 + FIRMWARE_UPDATE_HANDLERS;
    http_config.max_resp_headers   = 8;
    http_config.backlog_conn       = 1;
    http_config.keep_alive_enable  = true;
    http_config.keep_alive_idle    = 10;     // seconds
    http_config.keep_alive_interval = 10;    // seconds
    http_config.keep_alive_count = 5;
    http_config.open_fn = NULL;
    http_config.close_fn = NULL;
    http_config.uri_match_fn = httpd_uri_match_wildcard;    //NULL;
    http_config.lru_purge_enable = true;

	if (httpd_start(&http_server, &http_config) == ESP_OK) 
    {
        if (http_server != NULL)
        {
            // Registering the ws handler
            ESP_LOGI(TAG, "Registering ws handler");
            httpd_register_uri_handler(http_server, &ws);

            // before the one that takes all names
            firmware_update_register(http_server);

            ESP_LOGI(TAG, "Http register uri 1");
    	    //httpd_register_uri_handler(http_server, &index_get);
            httpd_register_uri_handler(http_server, &embedded_uri);           
        }
	}

    if (http_server == NULL)
    {
        ESP_LOGE(TAG, "Http server init failed!");
        return ESP_FAIL;
    }
    else
    {
        ESP_LOGI(TAG, "Http server init OK");
        return ESP_OK;
    }
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      
* NOTES:       
*****************************************************************************/
static void wifi_event_handler(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data)
{
    if (event_id == WIFI_EVENT_AP_STACONNECTED) 
    {
        wifi_event_ap_staconnected_t* event = (wifi_event_ap_staconnected_t*) event_data;
        ESP_LOGI(TAG, "station "MACSTR" join, AID=%d", MAC2STR(event->mac), event->aid);
        wifi_access_joined(&access_point, event->aid);
        control_set_wifi_status(1);
    } 
    else if (event_id == WIFI_EVENT_AP_STADISCONNECTED) 
    {
        wifi_event_ap_stadisconnected_t* event = (wifi_event_ap_stadisconnected_t*) event_data;
        ESP_LOGI(TAG, "station "MACSTR" leave, AID=%d", MAC2STR(event->mac), event->aid);
        wifi_access_left(&access_point, event->aid);
        control_set_wifi_status(wifi_access_has_clients(&access_point) ? 1 : 0);
    }
    else if ((event_base == WIFI_EVENT) && (event_id == WIFI_EVENT_STA_START))
    {
        esp_wifi_connect();
    }
    else if ((event_base == WIFI_EVENT) && (event_id == WIFI_EVENT_STA_DISCONNECTED))
    {
        if (s_retry_num < WIFI_STA_MAXIMUM_RETRY)
        {
            esp_wifi_connect();
            s_retry_num++;
            ESP_LOGI(TAG, "retry to connect to the AP");
        }
        else
        {
            xEventGroupSetBits(s_wifi_event_group, WIFI_FAIL_BIT);
        }
        wifi_connect_status = 0;
        control_set_wifi_status(0);
        ESP_LOGI(TAG, "connect to the AP fail");
    }
    else if ((event_base == IP_EVENT) && (event_id == IP_EVENT_STA_GOT_IP))
    {
        ip_event_got_ip_t *event = (ip_event_got_ip_t *)event_data;
        ESP_LOGI(TAG, "got ip:" IPSTR, IP2STR(&event->ip_info.ip));
        s_retry_num = 0;

        // save the IP
        LocaterData.ip_address = event->ip_info.ip;

        // also save as string
        snprintf(LocaterData.IP, sizeof(LocaterData.IP), IPSTR, IP2STR(&event->ip_info.ip));

        xEventGroupSetBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
        wifi_connect_status = 1;
        control_set_wifi_status(1);

        // show toast message with IP address
        char toast_text[50];
        snprintf(toast_text, sizeof(toast_text), "%s\n%s", ui_text("Connected to WiFi"), LocaterData.IP);
        UI_ShowToast(toast_text);
    }
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      
* NOTES:       
*****************************************************************************/
static void wifi_init_sta(void)
{
    esp_netif_t *sta_netif;
    char host_name[MAX_MDNS_NAME];
    esp_err_t err;

    err = esp_netif_init();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) 
    {
        ESP_ERROR_CHECK(err);
    }

    err = esp_event_loop_create_default();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) 
    {
        ESP_ERROR_CHECK(err);
    }

    sta_netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    if (sta_netif == NULL) 
    {
        sta_netif = esp_netif_create_default_wifi_sta();
    }

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    err = esp_wifi_init(&cfg);
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) 
    {
        ESP_ERROR_CHECK(err);
    }

    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL, NULL));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler, NULL, NULL));

    wifi_config_t wifi_config = {
        .sta = {
            // Setting a password implies station will connect to all security modes including WEP/WPA.
            // However these modes are deprecated and not advisable to be used. Incase your Access point
            // doesn't support WPA2, these mode can be enabled by commenting below line
            .threshold.authmode = WIFI_AUTH_WPA2_PSK,
            .scan_method = WIFI_ALL_CHANNEL_SCAN        // thanks to user "ft972" for reporting this
        },
    };

    // get credentials from config
    control_get_config_item_string(CONFIG_ITEM_WIFI_SSID, pWebConfig->wifi_ssid);
    control_get_config_item_string(CONFIG_ITEM_WIFI_PASSWORD, pWebConfig->wifi_password);

    // use the configured mDNS name as the DHCP hostname as well, so the device
    // is identifiable in the router instead of appearing as "espressif"    
    control_get_config_item_string(CONFIG_ITEM_MDNS_NAME, host_name);
    esp_netif_set_hostname(sta_netif, host_name);

    // set SSID and password
    copy_wifi_field(wifi_config.sta.ssid, sizeof(wifi_config.sta.ssid), pWebConfig->wifi_ssid);
    copy_wifi_field(wifi_config.sta.password, sizeof(wifi_config.sta.password), pWebConfig->wifi_password);

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "wifi_init_sta finished.");

    // Waiting until either the connection is established (WIFI_CONNECTED_BIT) or connection failed for the maximum
    // number of re-tries (WIFI_FAIL_BIT). The bits are set by event_handler() (see above) 
    EventBits_t bits = xEventGroupWaitBits(s_wifi_event_group,
                                           WIFI_CONNECTED_BIT | WIFI_FAIL_BIT,
                                           pdFALSE,
                                           pdFALSE,
                                           pdMS_TO_TICKS(WIFI_STA_WAIT_MS));

    // xEventGroupWaitBits() returns the bits before the call returned, hence we can test which event actually
    // happened. 
    if (bits & WIFI_CONNECTED_BIT)
    {
        ESP_LOGI(TAG, "connected to ap SSID:%s", pWebConfig->wifi_ssid);
    }
    else if (bits & WIFI_FAIL_BIT)
    {
        ESP_LOGI(TAG, "Failed to connect to SSID:%s", pWebConfig->wifi_ssid);
    }
    else
    {
        ESP_LOGW(TAG, "No address yet, going on without it");
    }
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      
* NOTES:       
*****************************************************************************/
static void wifi_init_softap(void)
{
    esp_err_t err;

    err = esp_netif_init();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) 
    {
        ESP_ERROR_CHECK(err);
    }

    err = esp_event_loop_create_default();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) 
    {
        ESP_ERROR_CHECK(err);
    }

    if (esp_netif_get_handle_from_ifkey("WIFI_AP_DEF") == NULL) 
    {
        esp_netif_create_default_wifi_ap();
    }

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    err = esp_wifi_init(&cfg);
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) 
    {
        ESP_ERROR_CHECK(err);
    }

    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL, NULL));

    wifi_config_t wifi_config = {
        .ap = {
            .channel = ESP_WIFI_CHANNEL,
            .max_connection = MAX_STA_CONN,
            .authmode = WIFI_AUTH_WPA_WPA2_PSK,
            .pmf_cfg = {
                .required = false,
            },
        },
    };
    
    // get credentials from config
    control_get_config_item_string(CONFIG_ITEM_WIFI_SSID, pWebConfig->wifi_ssid);
    control_get_config_item_string(CONFIG_ITEM_WIFI_PASSWORD, pWebConfig->wifi_password);

    // set SSID and password
    wifi_config.ap.ssid_len = copy_wifi_field(wifi_config.ap.ssid, sizeof(wifi_config.ap.ssid), pWebConfig->wifi_ssid);
    copy_wifi_field(wifi_config.ap.password, sizeof(wifi_config.ap.password), pWebConfig->wifi_password);

    if (wifi_config.ap.ssid_len == 0) 
    {
        wifi_config.ap.authmode = WIFI_AUTH_OPEN;
    }

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "wifi_init_softap finished. SSID:%s channel:%d", wifi_config.sta.ssid, ESP_WIFI_CHANNEL);
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      
* NOTES:       
*****************************************************************************/
void start_mdns_service()
{
    char mdns_name[MAX_MDNS_NAME];

    //initialize mDNS service
    esp_err_t err = mdns_init();
    if (err) 
    {
        ESP_LOGE(TAG, "MDNS Init failed: %d", err);
        return;
    }

    control_get_config_item_string(CONFIG_ITEM_MDNS_NAME, mdns_name);
    mdns_hostname_set(mdns_name);
    mdns_instance_name_set(mdns_name);

    mdns_txt_item_t serviceTxtData[] = {
        {"board", "ESP32-S3"},
    };

    if (mdns_service_add("Tonex-WebServer", "_http", "_tcp", 80, serviceTxtData, 1) != ESP_OK)
    {
        ESP_LOGE(TAG, "MDNS mdns_service_add failed");
    }
    
    if (mdns_service_subtype_add_for_host("Tonex-WebServer", "_http", "_tcp", NULL, "_server") != ESP_OK)
    {
        ESP_LOGE(TAG, "MDNS mdns_service_subtype_add_for_host failed");
    }
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      
* NOTES:       
*****************************************************************************/
static void wifi_kill_all(void)
{
    ESP_LOGI(TAG, "Wifi config stopping");
    stop_webserver();
    vTaskDelay(pdMS_TO_TICKS(5000));

    esp_wifi_stop();
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      
* NOTES:       
*****************************************************************************/
static void send_locater_broadcast(void) 
{   
    // Recreate socket if needed or after errors
    if (LocaterData.sock < 0 || LocaterData.consecutive_errors >= MAX_CONSECUTIVE_ERRORS) 
    {
        if (LocaterData.sock >= 0) 
        {
            close(LocaterData.sock);
            LocaterData.sock = -1;
        }
        
        LocaterData.sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        if (LocaterData.sock < 0) 
        {
            ESP_LOGE(TAG, "Failed to create Locater socket, retrying...");
            LocaterData.consecutive_errors++;
            return;
        }

        int broadcast = 1;
        if (setsockopt(LocaterData.sock, SOL_SOCKET, SO_BROADCAST, &broadcast, sizeof(broadcast)) < 0) 
        {
            ESP_LOGE(TAG, "Failed to set broadcast option: %d", errno);
            close(LocaterData.sock);
            LocaterData.sock = -1;
            LocaterData.consecutive_errors++;
            return;
        }
        
        LocaterData.broadcast_addr.sin_family = AF_INET;
        LocaterData.broadcast_addr.sin_port = htons(LOCATER_PORT);
        
        // generate UDP broadcast address
        esp_ip4_addr_t broadcast_addr;
        broadcast_addr.addr = LocaterData.ip_address.addr | htonl(0x000000FF);
        LocaterData.broadcast_addr.sin_addr.s_addr = broadcast_addr.addr; 
        memset(LocaterData.broadcast_addr.sin_zero, 0, sizeof(LocaterData.broadcast_addr.sin_zero));

        // Reset error counter on successful socket creation
        LocaterData.consecutive_errors = 0;
        ESP_LOGI(TAG, "Locater broadcast created to IP:" IPSTR, IP2STR(&broadcast_addr));
        ESP_LOGI(TAG, "Locater broadcast port: %d", (int)LOCATER_PORT);
    }
    
    snprintf(LocaterData.locater_packet, sizeof(LocaterData.locater_packet),
        "<?xml version=\"1.0\" encoding=\"utf-8\"?>"
        "<locater>\n"
        "<server>\n"
        "<ip>%s</ip>\n"
        "</server>\n"
        "</locater>",
        LocaterData.IP
        );

    ssize_t __attribute__((unused)) sent = sendto(LocaterData.sock, LocaterData.locater_packet, strlen(LocaterData.locater_packet), 0, (struct sockaddr *)&LocaterData.broadcast_addr, sizeof(LocaterData.broadcast_addr));
    
    // debug
    //ESP_LOGI(TAG, "Locater broadcast sent: %d", (int)sent);

    int error = 0;
    socklen_t err_len = sizeof(error);

    // read the socket status
    if (getsockopt(LocaterData.sock, SOL_SOCKET, SO_ERROR, &error, &err_len) < 0) 
    {
        ESP_LOGE(TAG, "getsockopt failed: %d (%s)", error, strerror(error));
    } 
    else 
    {
        if (error == 0) 
        {
            // no error
            LocaterData.consecutive_errors = 0;
        } 
        else 
        {
            ESP_LOGE(TAG, "Locater broadcast error %s", strerror(error));
            LocaterData.consecutive_errors++;
        }
    }
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      
* NOTES:       
*****************************************************************************/
static void wifi_config_task(void *arg)
{
    uint32_t tick_timer;
    uint8_t wifi_mode = control_get_config_item_int(CONFIG_ITEM_WIFI_MODE);
    uint32_t locater_timer;
    uint32_t reconnect_timer;

    ESP_LOGI(TAG, "Wifi config task start");

    // let everything settle and init
    vTaskDelay(pdMS_TO_TICKS(1000));

    ESP_LOGI(TAG, "Wifi config starting");
    s_wifi_event_group = xEventGroupCreate();

    pWebConfig = heap_caps_malloc(sizeof(tWebConfigData), MALLOC_CAP_SPIRAM);
    if (pWebConfig == NULL)
    {
        ESP_LOGE(TAG, "Failed to allocate pWebConfig buffer!");

        heap_caps_print_heap_info(MALLOC_CAP_SPIRAM);
        vTaskDelete(NULL);
        return;
    }

    // init mem
    memset((void*)pWebConfig, 0, sizeof(tWebConfigData));

    memset((void*)&LocaterData, 0, sizeof(LocaterData));
    LocaterData.sock = -1;

    // check wifi mode
    switch (wifi_mode)    
    {
        case WIFI_MODE_STATION:
        {
            // conect to AP
            wifi_init_sta();
        } break;

        case WIFI_MODE_ACCESS_POINT_TIMED:    // fall through
        case WIFI_MODE_ACCESS_POINT:          // fall through
        default:
        {
            // start up WiFi access point
            wifi_init_softap();
        } break;
    }

    // set the WiFi TX power. Some platforms seem to have stability issues on max power
    switch (control_get_config_item_int(CONFIG_ITEM_WIFI_TX_POWER))
    {
        case WIFI_TX_POWER_100:        
        {
            esp_wifi_set_max_tx_power(80);
        } break;

        case WIFI_TX_POWER_75:
        {
            esp_wifi_set_max_tx_power(66);
        } break;

        case WIFI_TX_POWER_50:
        {
            esp_wifi_set_max_tx_power(52);
        } break;

        case WIFI_TX_POWER_25:
        default:
        {
            esp_wifi_set_max_tx_power(28);
        } break;
    }

    int8_t power;
    esp_wifi_get_max_tx_power(&power);
    ESP_LOGI(TAG, "WiFi Tx power: %d dbm", (int)(power * 0.25f));

    start_mdns_service();

    // start web server
    http_server_init();

    // reset timers
    tick_timer = xTaskGetTickCount();
    locater_timer = xTaskGetTickCount();
    reconnect_timer = locater_timer;

    while (1) 
    {
        if ((wifi_mode == WIFI_MODE_STATION) && !wifi_connect_status && (s_retry_num >= WIFI_STA_MAXIMUM_RETRY)
          && ((xTaskGetTickCount() - reconnect_timer) >= pdMS_TO_TICKS(WIFI_STA_LATER_RETRY_MS)))
        {
            esp_wifi_connect();
            reconnect_timer = xTaskGetTickCount();
        }

        if ((wifi_mode == WIFI_MODE_ACCESS_POINT_TIMED) && wifi_access_should_stop(&access_point, pdTICKS_TO_MS(xTaskGetTickCount() - tick_timer)))
        {
            wifi_kill_all();
        }

        // check locater timer
        if ((xTaskGetTickCount() - locater_timer) > LOCATER_TIMER_MSEC)
        {
            // any clients? or connected to AP in station mode?
            if (wifi_access_has_clients(&access_point) || wifi_connect_status)
            {
                send_locater_broadcast();
            }
            locater_timer = xTaskGetTickCount();
        }

        vTaskDelay(pdMS_TO_TICKS(100));
	}
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      
* NOTES:       
*****************************************************************************/
void wifi_config_init(void)
{
    xTaskCreatePinnedToCore(wifi_config_task, "WIFI", WIFI_CONFIG_TASK_STACK_SIZE, NULL, WIFI_TASK_PRIORITY, NULL, 0);
}
