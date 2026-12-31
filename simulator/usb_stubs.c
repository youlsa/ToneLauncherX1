// What usb_tonex_one.c needs around it. Keeps the last requests and what the display would show
#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "esp_heap_caps.h"
#include "usb/usb_host.h"
#include "usb/cdc_acm_host.h"
#include "usb_comms.h"
#include "control.h"
#include "display.h"
#include "usb_stubs.h"

tUsbState usb_state;

uint32_t xTaskGetTickCount(void) { return usb_state.time_ms; }
void esp_restart(void) {}

SemaphoreHandle_t xSemaphoreCreateMutex(void) { return &usb_state; }
int xSemaphoreTake(SemaphoreHandle_t mutex, uint32_t ticks)
{
    usb_state.lock_errors += usb_state.locks != 0;
    usb_state.locks++;
    return pdTRUE;
}
void xSemaphoreGive(SemaphoreHandle_t mutex)
{
    usb_state.locks--;
    usb_state.lock_errors += usb_state.locks != 0;
}

esp_err_t usb_host_get_active_config_descriptor(usb_device_handle_t device, const usb_config_desc_t** config)
{
    static const usb_config_desc_t none;
    *config = &none;
    return ESP_OK;
}
esp_err_t cdc_acm_host_install(const void* config) { return ESP_OK; }
esp_err_t cdc_acm_host_uninstall(void) { return ESP_OK; }
esp_err_t cdc_acm_host_close(cdc_acm_dev_hdl_t device) { return ESP_OK; }
esp_err_t cdc_acm_host_line_coding_get(cdc_acm_dev_hdl_t device, cdc_acm_line_coding_t* coding) { memset(coding, 0, sizeof(*coding)); return ESP_OK; }
esp_err_t cdc_acm_host_line_coding_set(cdc_acm_dev_hdl_t device, const cdc_acm_line_coding_t* coding) { return ESP_OK; }
esp_err_t cdc_acm_host_set_control_line_state(cdc_acm_dev_hdl_t device, bool dtr, bool rts) { return ESP_OK; }
esp_err_t cdc_acm_host_open(uint16_t vid, uint16_t pid, uint8_t interface, const cdc_acm_host_device_config_t* config, cdc_acm_dev_hdl_t* device)
{
    usb_state.receive = config->data_cb;
    *device = &usb_state;
    return ESP_OK;
}
esp_err_t cdc_acm_host_data_tx_blocking(cdc_acm_dev_hdl_t device, const uint8_t* data, size_t length, uint32_t timeout_ms)
{
    usb_state.sent_count++;
    usb_state.sent_length = length;
    memcpy(usb_state.sent, data, (length < sizeof(usb_state.sent)) ? length : sizeof(usb_state.sent));
    if (usb_state.failures_left > 0)
    {
        usb_state.failures_left--;
        return ESP_FAIL;
    }
    return usb_state.send_fails ? ESP_FAIL : ESP_OK;
}

uint32_t control_get_config_item_int(uint32_t item) { return (item == CONFIG_ITEM_TOGGLE_BYPASS) ? usb_state.toggle_bypass : (item == CONFIG_ITEM_TONE_SYNC) ? usb_state.tone_sync : (item == CONFIG_ITEM_SAVE_PRESET_TO_SLOT) ? SAVE_PRESET_SLOT_C : 0; }
void control_sync_preset_name(uint16_t index, char* name)
{
    usb_state.bad_presets += index >= USB_PRESETS;
    if (index < USB_PRESETS)
    {
        snprintf(usb_state.names[index], sizeof(usb_state.names[index]), "%s", name);
    }
}
void control_sync_preset_details(uint16_t index, char* name)
{
    usb_state.bad_presets += index >= USB_PRESETS;
    usb_state.preset = index;
    usb_state.preset_shown++;
}
void control_set_sync_complete(void) { usb_state.is_synced = true; }
void control_set_usb_status(uint32_t status) {}
void control_update_footswitch_leds(void) {}
void control_request_save_tone_backup(void) { usb_state.backups++; }
void control_request_save_tone_origin(bool is_by_user) { usb_state.origins++; usb_state.is_kept_by_user = is_by_user; }
void control_request_save_tone_memory(uint16_t preset) { usb_state.memory_saves++; }
void control_request_save_scenes(uint16_t preset) {}
uint32_t control_get_current_preset_index(void) { return 0; }
void control_request_save_boost(void) {}
void control_request_save_event_log(void) {}
void usb_modify_parameter(uint16_t index, float value)
{
    usb_state.param = index;
    usb_state.value = value;
}
void control_get_preset_name(uint8_t index, char* name) { name[0] = 0; }
void midi_feedback_parameter_changed(uint16_t param, float value) { usb_state.feedbacks++; }
void UI_SetPresetLabel(uint16_t index, char* name) { usb_state.is_synced = false; }
void UI_RefreshParameterValues(void) { usb_state.refreshes++; }
void UI_ShowToast(char* text) { snprintf(usb_state.toast, sizeof(usb_state.toast), "%s", text); }
const char* ui_text(const char* text) { return text; }
