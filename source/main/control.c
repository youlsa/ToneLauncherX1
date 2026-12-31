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
#include <math.h>
#include "sdkconfig.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "esp_check.h"
#include "esp_log.h"
#include "usb/usb_host.h"
#include "driver/i2c_master.h"
#include "nvs_flash.h"
#include "esp_vfs.h"
#include "esp_vfs_fat.h"
#include "esp_ota_ops.h"
#include "sys/param.h"
#include "main.h"
#include "control.h"
#include "usb_comms.h"
#include "usb/usb_host.h"
#include "usb_tonex_one.h"
#include "footswitches.h"
#include "display.h"
#include "display_korean.h"
#include "wifi_config.h"
#include "task_priorities.h"
#include "tonex_params.h"
#include "SX1509.h"
#include "midi_helper.h"
#include "midi_feedback.h"
#include "midi_control.h"
#include "preset_favorites.h"
#include "event_log.h"
#include "restart_reason.h"
#include "crash_record.h"
#include "esp_app_desc.h"
#include "solo_boost.h"
#include "kept_messages.h"
#include "tone_memory.h"
#include "tone_sync.h"
#include "setlist.h"
#include "ui_language.h"
#include "skin_choice.h"
#include "tone_backup.h"
#include "tone_origin.h"
#include "utf8_text.h"
#include "tone_scenes.h"
#include "tap_tempo.h"
#include "display_korean.h"

#define CTRL_TASK_STACK_SIZE                (5 * 1024)      // a restart also stops the WiFi in it

#define NVS_USERDATA_NAME                   "userdata"
#define NVS_USERDATA_SKIN_CONF              "skinconf"
#define NVS_USERDATA_BT_CONF                "btconf"
#define NVS_USERDATA_SMIDI_CONF             "smidiconf"
#define NVS_USERDATA_GENERAL_CONF           "genconf"
#define NVS_USERDATA_FOOTSW_CONF            "footconf"
#define NVS_USERDATA_WIFI_CONF              "wificonf"
#define NVS_USERDATA_PRESET_ORDER_CONF      "porderconf"
#define NVS_USERDATA_PC_MAP_CONF            "pcmapconf"
#define NVS_USERDATA_LCD_PANEL_CONF         "lcdpanel"
#define NVS_USERDATA_SX1509_ADDRESS         "sx1509addr"

#define MAX_TEXT_LENGTH                     128
#define MAX_BT_CUSTOM_NAME                  25    
#define LEGACY_CONFIG_USER_COUNT            20

#define MAX_CONFIG_SAVE_RETRIES             10
#define CONTROL_QUEUE_WRITE_TIMEOUT         10000    // msec

enum CommandEvents
{
    EVENT_PRESET_DOWN,
    EVENT_PRESET_UP,
    EVENT_PRESET_INDEX,
    EVENT_BANK_INDEX,
    EVENT_AB_BANK_DOWN,
    EVENT_AB_BANK_UP,
    EVENT_SET_PRESET_NAME,
    EVENT_SET_PRESET_DETAILS,
    EVENT_SET_USB_STATUS,
    EVENT_SET_BT_STATUS,
    EVENT_SET_WIFI_STATUS,
    EVENT_SAVE_USER_DATA,
    EVENT_SET_USER_TEXT,
    EVENT_SET_CONFIG_ITEM_INT,
    EVENT_SET_CONFIG_ITEM_STRING,
    EVENT_TRIGGER_TAP_TEMPO,
    EVENT_UPDATE_FOOTSWITCH_LEDS,
    EVENT_SET_USB_HUB_STATUS,
    EVENT_RESET_CONFIG,
    EVENT_SET_PRESET_USER_TEXT,
    EVENT_SAVE_FAVORITES,
    EVENT_SAVE_SETLIST,
    EVENT_START_SETLIST,
    EVENT_SET_LANGUAGE,
    EVENT_SAVE_SCENES,
    EVENT_SAVE_TONE_BACKUP,
    EVENT_SAVE_TONE_ORIGIN,
    EVENT_SET_SKIN,
    EVENT_SAVE_TONE_MEMORY,
    EVENT_SAVE_BOOST,
    EVENT_SAVE_EVENT_LOG,
    EVENT_SAVE_TONE_FILE
};

typedef struct
{
    uint8_t Event;
    char Text[MAX_TEXT_LENGTH];
    uint32_t Value;
    uint32_t Item;
} tControlMessage;

// note: is obsolete
typedef struct __attribute__ ((packed)) 
{
    uint16_t SkinIndex;
    char PresetDescription[MAX_TEXT_LENGTH];
} tUserDataLegacy;

// note here: obsolete data, moved to other locations
typedef struct __attribute__ ((packed)) 
{
    tUserDataLegacy UserData[LEGACY_CONFIG_USER_COUNT];

    uint8_t BTMode;

    // bt client flags
    uint16_t BTClientMvaveChocolateEnable: 1;
    uint16_t BTClientXviveMD1Enable: 1;
    uint16_t BTClientCustomEnable: 1;
    uint16_t BTClientSpares: 13;

    // serial Midi flags
    uint8_t MidiSerialEnable: 1;
    uint8_t EnableBTmidiCC: 1;
    uint8_t MidiSpares: 6;

    uint8_t MidiChannel;

    // general flags
    uint16_t GeneralDoublePressToggleBypass: 1;
    uint16_t GeneralScreenRotation: 2;
    uint16_t GeneralLoopAround: 1;
    uint16_t GeneralSavePresetToSlot: 2;
    uint16_t GeneralSpare: 10;

    uint8_t FootswitchMode;
    char BTClientCustomName[MAX_BT_CUSTOM_NAME];

    // wifi
    uint8_t WiFiMode : 4;
    uint8_t WifiTxPower : 4;
    char WifiSSID[MAX_WIFI_SSID_PW];
    char WifiPassword[MAX_WIFI_SSID_PW];
    char MDNSName[MAX_MDNS_NAME];

    // external footswitches
    uint8_t ExternalFootswitchPresetLayout;
    tExternalFootswitchEffectConfig ExternalFootswitchEffectConfig[MAX_EXTERNAL_EFFECT_FOOTSWITCHES];

    // internal footswitches
    uint8_t InternalFootswitchPresetLayout;
    tExternalFootswitchEffectConfig InternalFootswitchEffectConfig[MAX_INTERNAL_EFFECT_FOOTSWITCHES];

    // preset order mapping
    uint8_t PresetOrder[MAX_SUPPORTED_PRESETS];
} tLegacyConfigData;

typedef struct __attribute__ ((packed)) 
{
    uint8_t BTMode;

    // bt client flags
    uint16_t BTClientMvaveChocolateEnable: 1;
    uint16_t BTClientXviveMD1Enable: 1;
    uint16_t BTClientCustomEnable: 1;
    uint16_t BTClientSpares: 13;

    char BTClientCustomName[MAX_BT_CUSTOM_NAME];
    char BTPeripheralName[MAX_BT_PERIPHERAL_NAME];
} tBluetoothConfig;

typedef struct __attribute__ ((packed)) 
{
    // serial Midi flags
    uint8_t MidiSerialEnable: 1;
    uint8_t EnableBTmidiCC: 1;
    uint8_t MidiFeedbackEnable: 1;
    uint8_t MidiSpares: 5;

    uint8_t MidiChannel;
} tSMidiConfig;

typedef struct __attribute__ ((packed)) 
{
    uint16_t GeneralDoublePressToggleBypass: 1;
    uint16_t GeneralScreenRotation: 2;
    uint16_t GeneralLoopAround: 1;
    uint16_t GeneralSavePresetToSlot: 2;
    uint16_t GeneralEnableTouchHigherSensitivity: 1;
    uint16_t GeneralHideBPM: 1;
    uint16_t GeneralToneSync: 2;
    uint16_t GeneralSpare: 6;
} tGeneralConfig;

typedef struct __attribute__ ((packed)) 
{    
    uint8_t WiFiMode : 4;
    uint8_t WifiTxPower : 4;

    char WifiSSID[MAX_WIFI_SSID_PW];
    char WifiPassword[MAX_WIFI_SSID_PW];
    char MDNSName[MAX_MDNS_NAME];
} tWiFiConfig;

typedef struct __attribute__ ((packed)) 
{ 
    uint8_t FootswitchMode;

    // external footswitches
    uint8_t ExternalFootswitchPresetLayout;
    tExternalFootswitchEffectConfig ExternalFootswitchEffectConfig[MAX_EXTERNAL_EFFECT_FOOTSWITCHES];

    // internal footswitches
    uint8_t InternalFootswitchPresetLayout;
    tExternalFootswitchEffectConfig InternalFootswitchEffectConfig[MAX_INTERNAL_EFFECT_FOOTSWITCHES];
} tFootSwitchConfig;

typedef struct __attribute__ ((packed)) 
{ 
    // preset order mapping
    uint8_t PresetOrder[MAX_SUPPORTED_PRESETS];
} tPresetOrderMappingConfig;

typedef struct __attribute__ ((packed)) 
{ 
    // program change mapping
    uint8_t PCMap[MAX_PC_MAP];
} tPCMapConfig;

typedef struct __attribute__ ((packed)) 
{ 
    // selected skin indexes
    uint8_t SkinIndex[MAX_SUPPORTED_PRESETS];
} tSkinConfig;

typedef struct __attribute__ ((packed)) 
{ 
    uint16_t PixelClock;        // units of 100 kHz. E.g. 1320 = 13.2 MHz
    uint16_t Porch;
} tLCDPanelConfig;

typedef struct 
{
    tBluetoothConfig BTConfig;
    tSMidiConfig MidiConfig;
    tGeneralConfig GeneralConfig;
    tWiFiConfig WiFiConfig;
    tFootSwitchConfig FootSwitchConfig;
    tPresetOrderMappingConfig PresetOrderMappingConfig;
    tSkinConfig SkinConfig;
    tPCMapConfig PCMapConfig;
    tLCDPanelConfig LCDPanelConfig;
    uint8_t SX1509Address;
} tConfigData;

typedef struct 
{
    uint32_t PresetIndex;                        // 0-based index
    uint8_t ABSlotBank;                          // 0-based AB slot bank (Slot A = bank*2, Slot B = bank*2+1)
    char PresetNames[MAX_SUPPORTED_PRESETS][MAX_PRESET_NAME_LENGTH];
    uint32_t USBStatus;
    uint32_t BTStatus;
    uint32_t WiFiStatus;
    tConfigData ConfigData;
    tTapTempo TapTempo;
    uint8_t SyncComplete;
    uint32_t USBHubStatus;
} tControlData;

#define MAX_KEPT_REQUESTS       32

static const char *TAG = "app_control";
static QueueHandle_t control_input_queue;
static tKeptMessages kept_requests;             // that didn't fit into the queue
static tControlData ControlData;

static uint8_t PresetIndexForOrderValue(uint8_t value);
static esp_err_t SaveUserData(void);
static esp_err_t ResetConfig(uint32_t groups);
static uint8_t LoadUserData(void);

static uint8_t process_control_command(tControlMessage* message);

static bool report_save(esp_err_t err)
{
    if (err != ESP_OK)
    {
        event_log_add(LOG_SAVE_FAILED, 0);
        UI_ShowToast((char*)ui_text("Not saved"));
    }
    return err == ESP_OK;
}

static void save_tone_origin(bool is_by_user)
{
    if (report_save(tone_origin_save()) && is_by_user)
    {
        UI_ShowToast((char*)ui_text("Tone saved"));
    }
}

static uint8_t SavePresetUserText(uint16_t preset_index, char* text);
static uint8_t LoadPresetUserText(uint16_t preset_index, char* text);
static void DumpUserConfig(void);
static uint8_t MigrateUserData(void);

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      
* NOTES:       
*****************************************************************************/
static void request_preset(uint8_t preset)
{
    if (preset >= usb_get_max_presets_for_connected_modeller())
    {
        ESP_LOGW(TAG, "Preset %d is invalid", (int)preset);
        return;
    }

    // send message to USB
    usb_set_preset(preset);
}

// each preset once, otherwise one of them can't be reached
static bool is_order_usable(const uint8_t* order)
{
    bool is_used[MAX_SUPPORTED_PRESETS] = {false};
    uint8_t max_presets = usb_get_max_presets_for_connected_modeller();

    for (uint8_t index = 0; index < max_presets; index++)
    {
        if ((order[index] >= max_presets) || is_used[order[index]])
        {
            return false;
        }
        is_used[order[index]] = true;
    }
    return true;
}

static void request_ordered_preset(uint32_t order_index)
{
    uint8_t max_presets = usb_get_max_presets_for_connected_modeller();

    if (order_index >= max_presets)
    {
        ESP_LOGW(TAG, "Preset index %d ignored, max is %d", (int)order_index, (int)max_presets);
        return;
    }

    request_preset(ControlData.ConfigData.PresetOrderMappingConfig.PresetOrder[order_index]);
}

// the scene and the tempo of the song that the setlist is at
static void play_song(void)
{
    tSetlistSong song;
    uint8_t scene;

    if (!setlist_get_song((uint8_t)setlist_get_position(), &song))
    {
        return;
    }
    scene = song.scene;
    if ((scene != 0) && !tone_scenes_is_saved(song.preset, scene - 1))
    {
        UI_ShowToast((char*)ui_text("The scene of this song is empty"));
        scene = 0;
    }
    if ((scene != 0) || (song.bpm != 0))
    {
        usb_request_song(song.preset, scene, song.bpm);
    }
}

static void step_setlist(bool is_forward, bool is_loop)
{
    int position = setlist_get_position();
    uint8_t previous = (position >= 0) ? setlist_get(position) : MAX_SUPPORTED_PRESETS;
    uint8_t preset;

    if (!setlist_step(is_forward, is_loop, &preset))
    {
        return;
    }
    // the same preset twice in a row: selecting it again could switch the bypass
    if ((preset != previous) || (preset != ControlData.PresetIndex))
    {
        request_preset(preset);
    }
    play_song();
}

static void step_preset(bool is_forward)
{
    bool is_loop = control_get_config_item_int(CONFIG_ITEM_LOOP_AROUND);
    int last = usb_get_max_presets_for_connected_modeller() - 1;
    int index = (int)control_get_current_preset_order_index() + (is_forward ? 1 : -1);

    if (ControlData.USBStatus == 0)
    {
        return;
    }
    if (setlist_is_started())
    {
        step_setlist(is_forward, is_loop);
        return;
    }
    if ((index < 0) || (index > last))
    {
        if (!is_loop)
        {
            return;
        }
        index = is_forward ? 0 : last;
    }
    request_ordered_preset(index);
}

static void start_setlist(void)
{
    uint8_t preset;

    if (setlist_start(ControlData.PresetIndex, &preset) && (ControlData.USBStatus != 0))
    {
        if (preset != ControlData.PresetIndex)
        {
            request_preset(preset);
        }
        play_song();
    }
}

static volatile tToneFileState tone_file_state = TONE_FILE_WAITING;

// tones that came from a file on the web page
static void save_tone_file(void)
{
    bool is_saved = tone_backup_save() == ESP_OK;

    for (uint16_t preset = 0; preset < TONE_BACKUP_PRESETS; preset++)
    {
        is_saved &= tone_scenes_save(preset) == ESP_OK;
    }
    tone_file_state = is_saved ? TONE_FILE_STORED : TONE_FILE_FAILED;
    report_save(is_saved ? ESP_OK : ESP_FAIL);
    if (is_saved)
    {
        UI_ShowToast((char*)ui_text("Tones loaded from the file"));
    }
}

static void save_last_changes(void)
{
    uint16_t preset;

    if (tone_sync_take_unsaved(&preset))
    {
        report_save(tone_memory_save(preset));
    }
}

static void handle_kept_requests(void)
{
    tControlMessage message;

    while (kept_messages_take(&kept_requests, (void*)&message))
    {
        process_control_command(&message);
    }
}

static void set_language(tLanguage language)
{
    bool was_english = ui_language_is_english();

    if (ui_language_save(language) != ESP_OK)
    {
        UI_ShowToast((char*)ui_text("Not saved"));
    }
    else if (ui_language_is_english() != was_english)
    {
        handle_kept_requests();
        save_last_changes();
        esp_restart();
    }
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      
* NOTES:       
*****************************************************************************/
static uint8_t process_control_command(tControlMessage* message)
{
    ESP_LOGI(TAG, "Control command %d", message->Event);

    // check what we got
    switch (message->Event)
    {
        case EVENT_PRESET_DOWN:
        {
            step_preset(false);
        } break;

        case EVENT_PRESET_UP:
        {
            step_preset(true);
        } break;

        case EVENT_PRESET_INDEX:
        {
            if (ControlData.USBStatus != 0)
            {
                request_ordered_preset(message->Value);
            }
        } break;

        case EVENT_BANK_INDEX:
        {
            // update UI
            UI_SetBankIndex(message->Value);
        } break;

        case EVENT_AB_BANK_DOWN:
        {
            if (ControlData.USBStatus != 0)
            {
                uint8_t max_bank = (usb_get_max_presets_for_connected_modeller() / 2) - 1;

                if (ControlData.ABSlotBank > 0)
                {
                    ControlData.ABSlotBank--;
                }
                else if (control_get_config_item_int(CONFIG_ITEM_LOOP_AROUND))
                {
                    ControlData.ABSlotBank = max_bank;
                }

                // load both slots, force A/B (Double) mode, activate Slot A and refresh display
                usb_set_ab_slots(ControlData.ABSlotBank * 2, ControlData.ABSlotBank * 2 + 1);
            }
        } break;

        case EVENT_AB_BANK_UP:
        {
            if (ControlData.USBStatus != 0)
            {
                uint8_t max_bank = (usb_get_max_presets_for_connected_modeller() / 2) - 1;

                if (ControlData.ABSlotBank < max_bank)
                {
                    ControlData.ABSlotBank++;
                }
                else if (control_get_config_item_int(CONFIG_ITEM_LOOP_AROUND))
                {
                    ControlData.ABSlotBank = 0;
                }

                // load both slots, force A/B (Double) mode, activate Slot A and refresh display
                usb_set_ab_slots(ControlData.ABSlotBank * 2, ControlData.ABSlotBank * 2 + 1);
            }
        } break;
        
        case EVENT_SET_PRESET_NAME:
        {
            memcpy((void*)ControlData.PresetNames[message->Value], (void*)message->Text, MAX_PRESET_NAME_LENGTH);
            ControlData.PresetNames[message->Value][MAX_PRESET_NAME_LENGTH - 1] = 0;
        } break;

        case EVENT_SET_PRESET_DETAILS:
        {
            static bool has_bank = false;
            bool is_other_preset = !has_bank || (ControlData.PresetIndex != message->Value);

            has_bank = true;
            ControlData.PresetIndex = message->Value;

            if (strlen(message->Text) > 0)
            {
                // update name text
                memcpy((void*)ControlData.PresetNames[message->Value], (void*)message->Text, MAX_PRESET_NAME_LENGTH);
                ControlData.PresetNames[message->Value][MAX_PRESET_NAME_LENGTH - 1] = 0;
            }
          
            // update UI
            UI_SetPresetLabel(PresetIndexForOrderValue(message->Value), ControlData.PresetNames[message->Value]);
            if (is_other_preset)
            {
                // otherwise a bank that was just chosen by footswitch would be lost
                UI_SetBankIndex(footswitches_follow_preset(control_get_current_preset_order_index()));
            }

            UI_SetAmpSkin(control_get_current_skin());

            char preset_user_text[MAX_PRESET_USER_TEXT_LENGTH] = {0};
            
            // load user text and set it
            LoadPresetUserText(message->Value, preset_user_text);
            UI_SetPresetDescription(preset_user_text);

        } break;

        case EVENT_SET_USB_STATUS:
        {
            ControlData.USBStatus = message->Value;

            // update UI
            UI_SetUSBStatus(ControlData.USBStatus);
        } break;

        case EVENT_SET_BT_STATUS:
        {
            ControlData.BTStatus = message->Value;

            // update UI
            UI_SetBTStatus(ControlData.BTStatus);
        } break;

        case EVENT_SET_WIFI_STATUS:
        {
            ControlData.WiFiStatus = message->Value;

            // update UI
            UI_SetWiFiStatus(ControlData.WiFiStatus);
        } break;

        case EVENT_SET_USB_HUB_STATUS:
        {
            ControlData.USBHubStatus = message->Value;

            // update UI
            UI_SetUSBHubStatus(ControlData.USBHubStatus);
        } break;

        case EVENT_SAVE_USER_DATA:
        {
            // save it
            bool is_saved = report_save(SaveUserData());

            // without a restart, the settings stay as they were made for now
            if (is_saved && (message->Value != 0))
            {
                ESP_LOGI(TAG, "Config save rebooting");
                handle_kept_requests();
                save_last_changes();
                vTaskDelay(10);
                esp_restart();
            }
        } break;

        case EVENT_RESET_CONFIG:
        {
            ESP_LOGW(TAG, "Config reset, groups 0x%X", (unsigned int)message->Value);

            esp_err_t err = ResetConfig(message->Value);
            if (err == ESP_OK)
            {
                save_last_changes();
                // the Bluetooth stack removes pairings in the background
                vTaskDelay(pdMS_TO_TICKS(500));
                esp_restart();
            }
            else
            {
                ESP_LOGE(TAG, "Config reset failed: %s", esp_err_to_name(err));
                UI_ShowToast((char*)ui_text("Reset failed"));
            }
        } break;

        case EVENT_SET_USER_TEXT:
        {
            // an empty one removes it
            report_save(SavePresetUserText(ControlData.PresetIndex, message->Text) ? ESP_OK : ESP_FAIL);
            UI_SetPresetDescription(message->Text);
        } break;

        case EVENT_SET_PRESET_USER_TEXT:
        {
            report_save(SavePresetUserText(message->Value, message->Text) ? ESP_OK : ESP_FAIL);
            if (message->Value == ControlData.PresetIndex)
            {
                UI_SetPresetDescription(message->Text);
            }
        } break;

        case EVENT_SAVE_FAVORITES:
        {
            report_save(preset_favorites_save());
        } break;

        case EVENT_SAVE_SETLIST:
        {
            report_save(setlist_save());
        } break;

        case EVENT_START_SETLIST:
        {
            start_setlist();
        } break;

        case EVENT_SET_LANGUAGE:
        {
            set_language((tLanguage)message->Value);
        } break;

        case EVENT_SAVE_SCENES:
        {
            UI_ShowToast((char*)ui_text((tone_scenes_save(message->Value) == ESP_OK) ? "Scene saved" : "Scene not saved"));
        } break;

        case EVENT_SAVE_TONE_BACKUP:
        {
            UI_ShowToast((char*)ui_text((tone_backup_save() == ESP_OK) ? "Tones backed up" : "Tones not backed up"));
        } break;

        case EVENT_SET_SKIN:
        {
            skin_choice_set(ControlData.PresetNames[ControlData.PresetIndex], (uint8_t)message->Value);
            report_save(skin_choice_save());
            UI_SetAmpSkin(control_get_current_skin());
        } break;

        case EVENT_SAVE_TONE_ORIGIN:
        {
            save_tone_origin(message->Value);
        } break;

        case EVENT_SAVE_TONE_MEMORY:
        {
            report_save(tone_memory_save(message->Value));
        } break;

        case EVENT_SAVE_BOOST:
        {
            report_save(solo_boost_save());
        } break;

        case EVENT_SAVE_TONE_FILE:
        {
            save_tone_file();
        } break;

        case EVENT_SAVE_EVENT_LOG:
        {
            event_log_save();
        } break;

        case EVENT_SET_CONFIG_ITEM_INT:
        {
            switch (message->Item)
            {
                case CONFIG_ITEM_BT_MODE:
                {
                    ESP_LOGI(TAG, "Config set BT mode %d", (int)message->Value);
                    ControlData.ConfigData.BTConfig.BTMode = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_MV_CHOC_ENABLE:
                {
                    ESP_LOGI(TAG, "Config set MV Choc enable %d", (int)message->Value);
                    ControlData.ConfigData.BTConfig.BTClientMvaveChocolateEnable = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_XV_MD1_ENABLE:
                {
                    ESP_LOGI(TAG, "Config set XV MD1 enable %d", (int)message->Value);
                    ControlData.ConfigData.BTConfig.BTClientXviveMD1Enable = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_CUSTOM_BT_ENABLE:
                {
                    ESP_LOGI(TAG, "Config set custom BT enable %d", (int)message->Value);
                    ControlData.ConfigData.BTConfig.BTClientCustomEnable = (uint8_t)message->Value;
                } break;
                
                case CONFIG_ITEM_MIDI_ENABLE:
                {
                    ESP_LOGI(TAG, "Config set Midi enable %d", (int)message->Value);
                    ControlData.ConfigData.MidiConfig.MidiSerialEnable = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_MIDI_CHANNEL:
                {
                    ESP_LOGI(TAG, "Config set Midi channel %d", (int)message->Value);
                    ControlData.ConfigData.MidiConfig.MidiChannel = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_TOGGLE_BYPASS:
                {
                    ESP_LOGI(TAG, "Config set Toggle Bypass %d", (int)message->Value);
                    ControlData.ConfigData.GeneralConfig.GeneralDoublePressToggleBypass = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_LOOP_AROUND:
                {
                    ESP_LOGI(TAG, "Config set Loop Around %d", (int)message->Value);
                    ControlData.ConfigData.GeneralConfig.GeneralLoopAround = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_FOOTSWITCH_MODE:
                {
                    ESP_LOGI(TAG, "Config set Footswitch Mode %d", (int)message->Value);
#ifdef DIRECT_GPIO_SWITCHES
                    if (message->Value > FOOTSWITCH_LAYOUT_1X4 && message->Value != FOOTSWITCH_LAYOUT_DISABLED)
                        break;
#endif
                    ControlData.ConfigData.FootSwitchConfig.FootswitchMode = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_ENABLE_BT_MIDI_CC:
                {
                    ESP_LOGI(TAG, "Config set BT Midi CC enable %d", (int)message->Value);
                    ControlData.ConfigData.MidiConfig.EnableBTmidiCC = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_MIDI_FEEDBACK_ENABLE:
                {
                    ESP_LOGI(TAG, "Config set MIDI feedback enable %d", (int)message->Value);
                    ControlData.ConfigData.MidiConfig.MidiFeedbackEnable = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_WIFI_MODE:
                {
                    ESP_LOGI(TAG, "Config set WiFi modee %d", (int)message->Value);
                    ControlData.ConfigData.WiFiConfig.WiFiMode = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_SCREEN_ROTATION:
                {
                    ESP_LOGI(TAG, "Config set screen rotation %d", (int)message->Value);
                    ControlData.ConfigData.GeneralConfig.GeneralScreenRotation = (uint8_t)message->Value & 0x03;
                } break;

                case CONFIG_ITEM_SAVE_PRESET_TO_SLOT:
                {
                    ESP_LOGI(TAG, "Config set save preset to slot %d", (int)message->Value);
                    ControlData.ConfigData.GeneralConfig.GeneralSavePresetToSlot = (uint8_t)message->Value & 0x03;
                } break;

                case CONFIG_ITEM_ENABLE_HIGHER_TOUCH_SENS:
                {
                    ESP_LOGI(TAG, "Config set higher touch sense %d", (int)message->Value);
                    ControlData.ConfigData.GeneralConfig.GeneralEnableTouchHigherSensitivity = (uint8_t)message->Value & 0x01;
                } break;
                
                case CONFIG_ITEM_DISABLE_BPM_FLASHER:
                {
                    ESP_LOGI(TAG, "Config set bpm display touch sense %d", (int)message->Value);
                    ControlData.ConfigData.GeneralConfig.GeneralHideBPM = (uint8_t)message->Value & 0x01;
                } break;

                case CONFIG_ITEM_TONE_SYNC:
                {
                    ESP_LOGI(TAG, "Config set tone sync %d", (int)message->Value);
                    ControlData.ConfigData.GeneralConfig.GeneralToneSync = (message->Value < TONE_SYNC_LAST) ? message->Value : TONE_SYNC_ASK;
                } break;

                case CONFIG_ITEM_WIFI_TX_POWER:
                {
                    ESP_LOGI(TAG, "Config set wifi tx power %d", (int)message->Value);
                    ControlData.ConfigData.WiFiConfig.WifiTxPower = (uint8_t)message->Value & 0x0F;
                } break;

                case CONFIG_ITEM_EXT_FOOTSW_PRESET_LAYOUT:
                {
                    ESP_LOGI(TAG, "Config set external footsw preset layout %d", (int)message->Value);
                    ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchPresetLayout = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_EXT_FOOTSW_EFFECT1_SW:
                {
                    ESP_LOGI(TAG, "Config set external footsw effect1 sw %d", (int)message->Value);
                    ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[0].Switch = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_EXT_FOOTSW_EFFECT1_CC:
                {
                    ESP_LOGI(TAG, "Config set external footsw effect1 CC %d", (int)message->Value);
                    ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[0].CC = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_EXT_FOOTSW_EFFECT1_VAL1:
                {
                    ESP_LOGI(TAG, "Config set external footsw effect1 Value_1 %d", (int)message->Value);
                    ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[0].Value_1 = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_EXT_FOOTSW_EFFECT1_VAL2:
                {
                    ESP_LOGI(TAG, "Config set external footsw effect1 Value_2 %d", (int)message->Value);
                    ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[0].Value_2 = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_EXT_FOOTSW_EFFECT2_SW:
                {
                    ESP_LOGI(TAG, "Config set external footsw effect2 sw %d", (int)message->Value);
                    ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[1].Switch = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_EXT_FOOTSW_EFFECT2_CC:
                {
                    ESP_LOGI(TAG, "Config set external footsw effect2 CC %d", (int)message->Value);
                    ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[1].CC = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_EXT_FOOTSW_EFFECT2_VAL1:
                {
                    ESP_LOGI(TAG, "Config set external footsw effect2 Value_1 %d", (int)message->Value);
                    ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[1].Value_1 = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_EXT_FOOTSW_EFFECT2_VAL2:
                {
                    ESP_LOGI(TAG, "Config set external footsw effect2 Value_2 %d", (int)message->Value);
                    ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[1].Value_2 = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_EXT_FOOTSW_EFFECT3_SW:
                {
                    ESP_LOGI(TAG, "Config set external footsw effect3 sw %d", (int)message->Value);
                    ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[2].Switch = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_EXT_FOOTSW_EFFECT3_CC:
                {
                    ESP_LOGI(TAG, "Config set external footsw effect3 CC %d", (int)message->Value);
                    ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[2].CC = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_EXT_FOOTSW_EFFECT3_VAL1:
                {
                    ESP_LOGI(TAG, "Config set external footsw effect3 Value_1 %d", (int)message->Value);
                    ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[2].Value_1 = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_EXT_FOOTSW_EFFECT3_VAL2:
                {
                    ESP_LOGI(TAG, "Config set external footsw effect3 Value_2 %d", (int)message->Value);
                    ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[2].Value_2 = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_EXT_FOOTSW_EFFECT4_SW:
                {
                    ESP_LOGI(TAG, "Config set external footsw effect4 sw %d", (int)message->Value);
                    ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[3].Switch = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_EXT_FOOTSW_EFFECT4_CC:
                {
                    ESP_LOGI(TAG, "Config set external footsw effect4 CC %d", (int)message->Value);
                    ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[3].CC = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_EXT_FOOTSW_EFFECT4_VAL1:
                {
                    ESP_LOGI(TAG, "Config set external footsw effect4 Value_1 %d", (int)message->Value);
                    ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[3].Value_1 = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_EXT_FOOTSW_EFFECT4_VAL2:
                {
                    ESP_LOGI(TAG, "Config set external footsw effect4 Value_2 %d", (int)message->Value);
                    ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[3].Value_2 = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_EXT_FOOTSW_EFFECT5_SW:
                {
                    ESP_LOGI(TAG, "Config set external footsw effect5 sw %d", (int)message->Value);
                    ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[4].Switch = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_EXT_FOOTSW_EFFECT5_CC:
                {
                    ESP_LOGI(TAG, "Config set external footsw effect5 CC %d", (int)message->Value);
                    ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[4].CC = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_EXT_FOOTSW_EFFECT5_VAL1:
                {
                    ESP_LOGI(TAG, "Config set external footsw effect5 Value_1 %d", (int)message->Value);
                    ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[4].Value_1 = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_EXT_FOOTSW_EFFECT5_VAL2:
                {
                    ESP_LOGI(TAG, "Config set external footsw effect5 Value_2 %d", (int)message->Value);
                    ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[4].Value_2 = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_EXT_FOOTSW_EFFECT6_SW:
                {
                    ESP_LOGI(TAG, "Config set external footsw effect6 sw %d", (int)message->Value);
                    ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[5].Switch = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_EXT_FOOTSW_EFFECT6_CC:
                {
                    ESP_LOGI(TAG, "Config set external footsw effect6 CC %d", (int)message->Value);
                    ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[5].CC = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_EXT_FOOTSW_EFFECT6_VAL1:
                {
                    ESP_LOGI(TAG, "Config set external footsw effect6 Value_1 %d", (int)message->Value);
                    ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[5].Value_1 = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_EXT_FOOTSW_EFFECT6_VAL2:
                {
                    ESP_LOGI(TAG, "Config set external footsw effect6 Value_2 %d", (int)message->Value);
                    ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[5].Value_2 = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_EXT_FOOTSW_EFFECT7_SW:
                {
                    ESP_LOGI(TAG, "Config set external footsw effect7 sw %d", (int)message->Value);
                    ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[6].Switch = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_EXT_FOOTSW_EFFECT7_CC:
                {
                    ESP_LOGI(TAG, "Config set external footsw effect7 CC %d", (int)message->Value);
                    ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[6].CC = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_EXT_FOOTSW_EFFECT7_VAL1:
                {
                    ESP_LOGI(TAG, "Config set external footsw effect7 Value_1 %d", (int)message->Value);
                    ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[6].Value_1 = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_EXT_FOOTSW_EFFECT7_VAL2:
                {
                    ESP_LOGI(TAG, "Config set external footsw effect7 Value_2 %d", (int)message->Value);
                    ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[6].Value_2 = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_EXT_FOOTSW_EFFECT8_SW:
                {
                    ESP_LOGI(TAG, "Config set external footsw effect8 sw %d", (int)message->Value);
                    ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[7].Switch = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_EXT_FOOTSW_EFFECT8_CC:
                {
                    ESP_LOGI(TAG, "Config set external footsw effect8 CC %d", (int)message->Value);
                    ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[7].CC = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_EXT_FOOTSW_EFFECT8_VAL1:
                {
                    ESP_LOGI(TAG, "Config set external footsw effect8 Value_1 %d", (int)message->Value);
                    ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[7].Value_1 = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_EXT_FOOTSW_EFFECT8_VAL2:
                {
                    ESP_LOGI(TAG, "Config set external footsw effect8 Value_2 %d", (int)message->Value);
                    ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[7].Value_2 = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_INT_FOOTSW_EFFECT1_SW:
                {
                    ESP_LOGI(TAG, "Config set internal footsw effect1 sw %d", (int)message->Value);
                    ControlData.ConfigData.FootSwitchConfig.InternalFootswitchEffectConfig[0].Switch = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_INT_FOOTSW_EFFECT1_CC:
                {
                    ESP_LOGI(TAG, "Config set internal footsw effect1 CC %d", (int)message->Value);
                    ControlData.ConfigData.FootSwitchConfig.InternalFootswitchEffectConfig[0].CC = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_INT_FOOTSW_EFFECT1_VAL1:
                {
                    ESP_LOGI(TAG, "Config set internal footsw effect1 Value_1 %d", (int)message->Value);
                    ControlData.ConfigData.FootSwitchConfig.InternalFootswitchEffectConfig[0].Value_1 = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_INT_FOOTSW_EFFECT1_VAL2:
                {
                    ESP_LOGI(TAG, "Config set internal footsw effect1 Value_2 %d", (int)message->Value);
                    ControlData.ConfigData.FootSwitchConfig.InternalFootswitchEffectConfig[0].Value_2 = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_INT_FOOTSW_EFFECT2_SW:
                {
                    ESP_LOGI(TAG, "Config set internal footsw effect2 sw %d", (int)message->Value);
                    ControlData.ConfigData.FootSwitchConfig.InternalFootswitchEffectConfig[1].Switch = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_INT_FOOTSW_EFFECT2_CC:
                {
                    ESP_LOGI(TAG, "Config set internal footsw effect2 CC %d", (int)message->Value);
                    ControlData.ConfigData.FootSwitchConfig.InternalFootswitchEffectConfig[1].CC = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_INT_FOOTSW_EFFECT2_VAL1:
                {
                    ESP_LOGI(TAG, "Config set internal footsw effect2 Value_1 %d", (int)message->Value);
                    ControlData.ConfigData.FootSwitchConfig.InternalFootswitchEffectConfig[1].Value_1 = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_INT_FOOTSW_EFFECT2_VAL2:
                {
                    ESP_LOGI(TAG, "Config set internal footsw effect2 Value_2 %d", (int)message->Value);
                    ControlData.ConfigData.FootSwitchConfig.InternalFootswitchEffectConfig[1].Value_2 = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_INT_FOOTSW_EFFECT3_SW:
                {
                    ESP_LOGI(TAG, "Config set internal footsw effect3 sw %d", (int)message->Value);
                    ControlData.ConfigData.FootSwitchConfig.InternalFootswitchEffectConfig[2].Switch = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_INT_FOOTSW_EFFECT3_CC:
                {
                    ESP_LOGI(TAG, "Config set internal footsw effect3 CC %d", (int)message->Value);
                    ControlData.ConfigData.FootSwitchConfig.InternalFootswitchEffectConfig[2].CC = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_INT_FOOTSW_EFFECT3_VAL1:
                {
                    ESP_LOGI(TAG, "Config set internal footsw effect3 Value_1 %d", (int)message->Value);
                    ControlData.ConfigData.FootSwitchConfig.InternalFootswitchEffectConfig[2].Value_1 = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_INT_FOOTSW_EFFECT3_VAL2:
                {
                    ESP_LOGI(TAG, "Config set internal footsw effect3 Value_2 %d", (int)message->Value);
                    ControlData.ConfigData.FootSwitchConfig.InternalFootswitchEffectConfig[2].Value_2 = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_INT_FOOTSW_EFFECT4_SW:
                {
                    ESP_LOGI(TAG, "Config set internal footsw effect4 sw %d", (int)message->Value);
                    ControlData.ConfigData.FootSwitchConfig.InternalFootswitchEffectConfig[3].Switch = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_INT_FOOTSW_EFFECT4_CC:
                {
                    ESP_LOGI(TAG, "Config set internal footsw effect4 CC %d", (int)message->Value);
                    ControlData.ConfigData.FootSwitchConfig.InternalFootswitchEffectConfig[3].CC = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_INT_FOOTSW_EFFECT4_VAL1:
                {
                    ESP_LOGI(TAG, "Config set internal footsw effect4 Value_1 %d", (int)message->Value);
                    ControlData.ConfigData.FootSwitchConfig.InternalFootswitchEffectConfig[3].Value_1 = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_INT_FOOTSW_EFFECT4_VAL2:
                {
                    ESP_LOGI(TAG, "Config set internal footsw effect4 Value_2 %d", (int)message->Value);
                    ControlData.ConfigData.FootSwitchConfig.InternalFootswitchEffectConfig[3].Value_2 = (uint8_t)message->Value;
                } break;

                case CONFIG_ITEM_INT_LCD_PANEL_PIXEL_CLOCK:
                {
                    ESP_LOGI(TAG, "Config set LCD pixel clock %d", (int)message->Value);
                    ControlData.ConfigData.LCDPanelConfig.PixelClock = (uint16_t)message->Value;
                } break;

                case CONFIG_ITEM_INT_LCD_PANEL_PORCH:
                {
                    ESP_LOGI(TAG, "Config set LCD porch %d", (int)message->Value);
                    ControlData.ConfigData.LCDPanelConfig.Porch = (uint16_t)message->Value;
                } break;

                case CONFIG_ITEM_SX1509_ADDRESS:
                {
                    if (SX1509_IsAddressValid(message->Value))
                    {
                        ControlData.ConfigData.SX1509Address = (uint8_t)message->Value;
                    }
                    else
                    {
                        ESP_LOGW(TAG, "Ignoring invalid SX1509 I2C address 0x%02X", (unsigned int)message->Value);
                    }
                } break;
            }
        } break;

        case EVENT_SET_CONFIG_ITEM_STRING:
        {
            switch (message->Item)
            {
                case CONFIG_ITEM_BT_CUSTOM_NAME:
                {
                    ESP_LOGI(TAG, "Config set custom BT name %s", message->Text);
                    strncpy(ControlData.ConfigData.BTConfig.BTClientCustomName, message->Text, MAX_BT_CUSTOM_NAME - 1);
                    ControlData.ConfigData.BTConfig.BTClientCustomName[MAX_BT_CUSTOM_NAME - 1] = 0;
                } break;

                case CONFIG_ITEM_WIFI_SSID:
                {
                    ESP_LOGI(TAG, "Config set WiFi SSID %s", message->Text);
                    strncpy(ControlData.ConfigData.WiFiConfig.WifiSSID, message->Text, MAX_WIFI_SSID_PW - 1);
                    ControlData.ConfigData.WiFiConfig.WifiSSID[MAX_WIFI_SSID_PW - 1] = 0;
                } break;

                case CONFIG_ITEM_WIFI_PASSWORD:
                {
                    ESP_LOGI(TAG, "Config set WiFi password <hidden>");
                    strncpy(ControlData.ConfigData.WiFiConfig.WifiPassword, message->Text, MAX_WIFI_SSID_PW - 1);
                    ControlData.ConfigData.WiFiConfig.WifiPassword[MAX_WIFI_SSID_PW - 1] = 0;
                } break;

                case CONFIG_ITEM_MDNS_NAME:
                {
                    ESP_LOGI(TAG, "Config set MDNS name %s", message->Text);
                    strncpy(ControlData.ConfigData.WiFiConfig.MDNSName, message->Text, MAX_MDNS_NAME - 1);
                    ControlData.ConfigData.WiFiConfig.MDNSName[MAX_MDNS_NAME - 1] = 0;
                } break;

                case CONFIG_ITEM_BT_PERIPHERAL_NAME:
                {
                    ESP_LOGI(TAG, "Config set BT perhiperal name %s", message->Text);
                    strncpy(ControlData.ConfigData.BTConfig.BTPeripheralName, message->Text, MAX_BT_PERIPHERAL_NAME - 1);
                    ControlData.ConfigData.BTConfig.BTPeripheralName[MAX_BT_PERIPHERAL_NAME - 1] = 0;
                } break;
            }
        } break;

        case EVENT_TRIGGER_TAP_TEMPO:
        {
            float bpm;

            if (tap_tempo_add(&ControlData.TapTempo, pdTICKS_TO_MS(xTaskGetTickCount()), &bpm))
            {
                ESP_LOGI(TAG, "Tap Tempo BPM = %d", (int)bpm);
                usb_modify_parameter(TONEX_GLOBAL_BPM, bpm);
            }
        } break;

        case EVENT_UPDATE_FOOTSWITCH_LEDS:
        {
        } break;
    }

    return 1;
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      
* NOTES:       
*****************************************************************************/
void control_request_preset_down(void)
{
    tControlMessage message;

    ESP_LOGI(TAG, "control_request_preset_down");            

    message.Event = EVENT_PRESET_DOWN;

    // send to queue
    if (xQueueSend(control_input_queue, (void*)&message, pdMS_TO_TICKS(CONTROL_QUEUE_WRITE_TIMEOUT)) != pdPASS)
    {
        ESP_LOGE(TAG, "control_request_preset_down queue send failed!");            
    }
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      
* NOTES:       
*****************************************************************************/
void control_request_preset_up(void)
{
    tControlMessage message;

    ESP_LOGI(TAG, "control_request_preset_up");

    message.Event = EVENT_PRESET_UP;

    // send to queue
    if (xQueueSend(control_input_queue, (void*)&message, pdMS_TO_TICKS(CONTROL_QUEUE_WRITE_TIMEOUT)) != pdPASS)
    {
        ESP_LOGE(TAG, "control_request_preset_up queue send failed!");            
    }
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      
* NOTES:       
*****************************************************************************/
void control_request_preset_index(uint8_t index)
{
    tControlMessage message;

    ESP_LOGI(TAG, "control_request_preset_index %d", index);

    message.Event = EVENT_PRESET_INDEX;
    message.Value = index;

    // send to queue
    if (xQueueSend(control_input_queue, (void*)&message, pdMS_TO_TICKS(CONTROL_QUEUE_WRITE_TIMEOUT)) != pdPASS)
    {
        ESP_LOGE(TAG, "control_request_preset_index queue send failed!");            
    }
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      
* NOTES:       
*****************************************************************************/
void control_request_bank_index(uint8_t index)
{
    tControlMessage message;

    ESP_LOGI(TAG, "control_request_bank_index %d", index);

    message.Event = EVENT_BANK_INDEX;
    message.Value = index;

    // send to queue
    if (xQueueSend(control_input_queue, (void*)&message, pdMS_TO_TICKS(CONTROL_QUEUE_WRITE_TIMEOUT)) != pdPASS)
    {
        ESP_LOGE(TAG, "control_request_bank_index queue send failed!");            
    }
}


/****************************************************************************
* NAME:
* DESCRIPTION:
* PARAMETERS:
* RETURN:
* NOTES:
*****************************************************************************/
void control_request_ab_bank_down(void)
{
    tControlMessage message;

    ESP_LOGI(TAG, "control_request_ab_bank_down");

    message.Event = EVENT_AB_BANK_DOWN;

    // send to queue
    if (xQueueSend(control_input_queue, (void*)&message, pdMS_TO_TICKS(CONTROL_QUEUE_WRITE_TIMEOUT)) != pdPASS)
    {
        ESP_LOGE(TAG, "control_request_ab_bank_down queue send failed!");
    }
}

/****************************************************************************
* NAME:
* DESCRIPTION:
* PARAMETERS:
* RETURN:
* NOTES:
*****************************************************************************/
void control_request_ab_bank_up(void)
{
    tControlMessage message;

    ESP_LOGI(TAG, "control_request_ab_bank_up");

    message.Event = EVENT_AB_BANK_UP;

    // send to queue
    if (xQueueSend(control_input_queue, (void*)&message, pdMS_TO_TICKS(CONTROL_QUEUE_WRITE_TIMEOUT)) != pdPASS)
    {
        ESP_LOGE(TAG, "control_request_ab_bank_up queue send failed!");
    }
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      
* NOTES:       
*****************************************************************************/
void control_sync_preset_name(uint16_t index, char* name)
{
    tControlMessage message;

    ESP_LOGI(TAG, "control_sync_preset_name: index: %d, name: %s", (int)index, name);            

    message.Event = EVENT_SET_PRESET_NAME;
    message.Value = index;

    // ensure string is null terminated
    message.Text[0] = 0;
    strncpy(message.Text, name, MAX_TEXT_LENGTH - 1);

    // send to queue
    if (xQueueSend(control_input_queue, (void*)&message, pdMS_TO_TICKS(CONTROL_QUEUE_WRITE_TIMEOUT)) != pdPASS)
    {
        ESP_LOGE(TAG, "control_sync_preset_name queue send failed!");            
    }
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      
* NOTES:       
*****************************************************************************/
void control_sync_preset_details(uint16_t index, char* name)
{
    tControlMessage message;

    ESP_LOGI(TAG, "control_sync_preset_details index: %d, name: %s", (int)index, name);

    if (ControlData.SyncComplete && ControlData.PresetIndex != index)
    {
        control_reset_sync_complete();
    }

    message.Event = EVENT_SET_PRESET_DETAILS;
    message.Value = index;

    // ensure string is null terminated
    message.Text[0] = 0;
    strncpy(message.Text, name, MAX_TEXT_LENGTH - 1);

    // send to queue
    if (xQueueSend(control_input_queue, (void*)&message, pdMS_TO_TICKS(CONTROL_QUEUE_WRITE_TIMEOUT)) != pdPASS)
    {
        ESP_LOGE(TAG, "control_sync_preset_details queue send failed!");            
    }
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      
* NOTES:       
*****************************************************************************/
void control_set_user_text(char* text)
{
    tControlMessage message;

    ESP_LOGI(TAG, "control_set_user_text");            

    message.Event = EVENT_SET_USER_TEXT;

    // ensure string is null terminated
    message.Text[0] = 0;
    strncat(message.Text, text, MAX_TEXT_LENGTH - 1);

    // send to queue
    if (xQueueSend(control_input_queue, (void*)&message, pdMS_TO_TICKS(CONTROL_QUEUE_WRITE_TIMEOUT)) != pdPASS)
    {
        ESP_LOGE(TAG, "control_set_user_text queue send failed!");            
    }
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      
* NOTES:       
*****************************************************************************/
void control_set_usb_status(uint32_t status)
{
    tControlMessage message;

    ESP_LOGI(TAG, "control_set_usb_status");

    message.Event = EVENT_SET_USB_STATUS;
    message.Value = status;

    // send to queue
    if (xQueueSend(control_input_queue, (void*)&message, pdMS_TO_TICKS(CONTROL_QUEUE_WRITE_TIMEOUT)) != pdPASS)
    {
        ESP_LOGE(TAG, "control_set_usb_status queue send failed!");            
    }
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      
* NOTES:       
*****************************************************************************/
void control_set_bt_status(uint32_t status)
{
    tControlMessage message;

    ESP_LOGI(TAG, "control_set_bt_status");

    message.Event = EVENT_SET_BT_STATUS;
    message.Value = status;

    // send to queue
    if (xQueueSend(control_input_queue, (void*)&message, pdMS_TO_TICKS(CONTROL_QUEUE_WRITE_TIMEOUT)) != pdPASS)
    {
        ESP_LOGE(TAG, "control_set_usb_status queue send failed!");            
    }
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      
* NOTES:       
*****************************************************************************/
void control_set_wifi_status(uint32_t status)
{
    tControlMessage message;

    ESP_LOGI(TAG, "control_set_wifi_status %d", (int)status);

    message.Event = EVENT_SET_WIFI_STATUS;
    message.Value = status;

    // send to queue
    if (xQueueSend(control_input_queue, (void*)&message, pdMS_TO_TICKS(CONTROL_QUEUE_WRITE_TIMEOUT)) != pdPASS)
    {
        ESP_LOGE(TAG, "control_set_wifi_status queue send failed!");            
    }
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      
* NOTES:       
*****************************************************************************/
void control_set_usb_hub_status(uint32_t status)
{
    tControlMessage message;

    ESP_LOGI(TAG, "control_set_usb_hub_status %d", (int)status);

    message.Event = EVENT_SET_USB_HUB_STATUS;
    message.Value = status;

    // send to queue
    if (xQueueSend(control_input_queue, (void*)&message, pdMS_TO_TICKS(CONTROL_QUEUE_WRITE_TIMEOUT)) != pdPASS)
    {
        ESP_LOGE(TAG, "control_set_usb_hub_status queue send failed!");            
    }
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      
* NOTES:       
*****************************************************************************/
void control_save_user_data(uint8_t reboot)
{
    tControlMessage message;

    ESP_LOGI(TAG, "control_save_user_data");

    message.Event = EVENT_SAVE_USER_DATA;
    message.Value = reboot;

    // send to queue
    if (xQueueSend(control_input_queue, (void*)&message, pdMS_TO_TICKS(CONTROL_QUEUE_WRITE_TIMEOUT)) != pdPASS)
    {
        ESP_LOGE(TAG, "control_save_user_data queue send failed!");            
    }
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      none
* NOTES:       none
****************************************************************************/
void control_trigger_tap_tempo(void)
{
    tControlMessage message;

    ESP_LOGI(TAG, "control_trigger_tap_tempo");

    message.Event = EVENT_TRIGGER_TAP_TEMPO;

    // send to queue
    if (xQueueSend(control_input_queue, (void*)&message, pdMS_TO_TICKS(CONTROL_QUEUE_WRITE_TIMEOUT)) != pdPASS)
    {
        ESP_LOGE(TAG, "control_trigger_tap_tempo queue send failed!");            
    }
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      none
* NOTES:       none
****************************************************************************/
void control_update_footswitch_leds(void)
{
    tControlMessage message;

    ESP_LOGI(TAG, "control_update_footswitch_leds");

    message.Event = EVENT_UPDATE_FOOTSWITCH_LEDS;

    // send to queue
    if (xQueueSend(control_input_queue, (void*)&message, pdMS_TO_TICKS(CONTROL_QUEUE_WRITE_TIMEOUT)) != pdPASS)
    {
        ESP_LOGE(TAG, "control_update_footswitch_leds queue send failed!");            
    }
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      
* NOTES:       
*****************************************************************************/
uint32_t control_get_current_preset_index(void)
{
    return ControlData.PresetIndex;
}  

/****************************************************************************
* NAME:
* DESCRIPTION:
* PARAMETERS:
* RETURN:
* NOTES:
*****************************************************************************/
uint32_t control_get_current_preset_order_index(void)
{
    uint8_t order_index =
        PresetIndexForOrderValue((uint8_t)ControlData.PresetIndex);
    return order_index == (uint8_t)-1
        ? ControlData.PresetIndex
        : order_index;
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      
* NOTES:       
*****************************************************************************/
uint8_t control_get_preset_skin(uint8_t preset)
{
    return (preset < MAX_SUPPORTED_PRESETS) ? ControlData.ConfigData.SkinConfig.SkinIndex[preset] : 0;
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      
* NOTES:       
*****************************************************************************/
void control_set_preset_skin(uint8_t preset, uint32_t skin)
{
    if ((preset < MAX_SUPPORTED_PRESETS) && (skin < SKIN_MAX))
    {
        ControlData.ConfigData.SkinConfig.SkinIndex[preset] = (uint8_t)skin;
    }
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      
* NOTES:       
*****************************************************************************/
void control_get_preset_user_text(uint8_t preset, char* dest)
{
    memset((void*)dest, 0, MAX_PRESET_USER_TEXT_LENGTH);
    LoadPresetUserText(preset, dest);
    dest[MAX_PRESET_USER_TEXT_LENGTH - 1] = 0;
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      
* NOTES:       
*****************************************************************************/
void control_set_preset_user_text(uint8_t preset, const char* text)
{
    tControlMessage message;

    message.Event = EVENT_SET_PRESET_USER_TEXT;
    message.Value = preset;
    snprintf(message.Text, sizeof(message.Text), "%s", text);

    if (xQueueSend(control_input_queue, (void*)&message, pdMS_TO_TICKS(CONTROL_QUEUE_WRITE_TIMEOUT)) != pdPASS)
    {
        ESP_LOGE(TAG, "control_set_preset_user_text queue send failed!");
    }
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      
* NOTES:       
*****************************************************************************/
static bool is_same_request(const void* first, const void* second)
{
    const tControlMessage* message = (const tControlMessage*)first;
    const tControlMessage* other = (const tControlMessage*)second;

    return (message->Event == other->Event) && (message->Value == other->Value);
}

// The caller can't wait, but nothing may be lost: a save would be missing after the next start
static void request_event(uint8_t event, uint32_t value)
{
    tControlMessage message = {.Event = event, .Value = value};

    if ((xQueueSend(control_input_queue, (void*)&message, 0) != pdPASS) && !kept_messages_add(&kept_requests, (void*)&message))
    {
        ESP_LOGE(TAG, "Queue send of event %d failed!", (int)event);
    }
}

void control_request_save_favorites(void)
{
    request_event(EVENT_SAVE_FAVORITES, 0);
}

void control_request_save_setlist(void)
{
    request_event(EVENT_SAVE_SETLIST, 0);
}

void control_save_lists(void)
{
    const uint8_t events[] = {EVENT_SAVE_FAVORITES, EVENT_SAVE_SETLIST};

    for (size_t index = 0; index < sizeof(events); index++)
    {
        tControlMessage message = {.Event = events[index]};

        if (xQueueSend(control_input_queue, (void*)&message, pdMS_TO_TICKS(CONTROL_QUEUE_WRITE_TIMEOUT)) != pdPASS)
        {
            ESP_LOGE(TAG, "control_save_lists queue send failed!");
        }
    }
}

void control_request_save_tone_file(void)
{
    tone_file_state = TONE_FILE_WAITING;
    request_event(EVENT_SAVE_TONE_FILE, 0);
}

tToneFileState control_get_tone_file_state(void)
{
    return tone_file_state;
}

void control_request_setlist_start(void)
{
    request_event(EVENT_START_SETLIST, 0);
}

uint8_t control_get_current_skin(void)
{
    return skin_choice_get(ControlData.PresetNames[ControlData.PresetIndex]);
}

void control_request_skin(uint8_t skin)
{
    request_event(EVENT_SET_SKIN, skin);
}

void control_request_language(tLanguage language)
{
    request_event(EVENT_SET_LANGUAGE, language);
}

void control_request_save_tone_memory(uint16_t preset)
{
    request_event(EVENT_SAVE_TONE_MEMORY, preset);
}

void control_request_save_boost(void)
{
    request_event(EVENT_SAVE_BOOST, 0);
}

void control_request_save_event_log(void)
{
    if (control_input_queue != NULL)
    {
        request_event(EVENT_SAVE_EVENT_LOG, 0);
    }
}

void control_request_save_tone_backup(void)
{
    request_event(EVENT_SAVE_TONE_BACKUP, 0);
}

void control_request_save_tone_origin(bool is_by_user)
{
    request_event(EVENT_SAVE_TONE_ORIGIN, is_by_user);
}

void control_request_save_scenes(uint16_t preset)
{
    request_event(EVENT_SAVE_SCENES, preset);
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      
* NOTES:       
*****************************************************************************/
void control_get_preset_name(uint8_t preset, char* dest)
{
    dest[0] = 0;

    if (preset < MAX_SUPPORTED_PRESETS)
    {
        memcpy((void*)dest, (void*)ControlData.PresetNames[preset], MAX_PRESET_NAME_LENGTH);
        dest[MAX_PRESET_NAME_LENGTH - 1] = 0;
    }
}

void control_get_current_preset_name(char* dest)
{
    memcpy((void*)dest, (void*)ControlData.PresetNames[control_get_current_preset_index()], MAX_PRESET_NAME_LENGTH);
    dest[MAX_PRESET_NAME_LENGTH - 1] = 0;
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      
* NOTES:       
*****************************************************************************/
void control_set_config_item_int(uint32_t item, uint32_t status)
{
    tControlMessage message;

    ESP_LOGI(TAG, "control_set_config_item_int: %d %d", (int)item, (int)status);

    message.Event = EVENT_SET_CONFIG_ITEM_INT;
    message.Value = status;
    message.Item = item;

    for (uint32_t retries = 0; retries < MAX_CONFIG_SAVE_RETRIES; retries++)
    {
        // send to queue
        if (xQueueSend(control_input_queue, (void*)&message, pdMS_TO_TICKS(100)) == pdPASS)
        {
            // all good
            return;
        }

        ESP_LOGW(TAG, "control_set_config_item_int queue send retry");            
    }

    ESP_LOGE(TAG, "control_set_config_item_int queue send failed!");            
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      
* NOTES:       
*****************************************************************************/
void control_set_config_item_string(uint32_t item, char* name)
{
    tControlMessage message;

    ESP_LOGI(TAG, "control_set_config_item_string: %d", (int)item);

    message.Event = EVENT_SET_CONFIG_ITEM_STRING;

    // ensure string is null terminated
    message.Text[0] = 0;
    strncpy(message.Text, name, MAX_TEXT_LENGTH - 1);
    message.Item = item;

    for (uint32_t retries = 0; retries < MAX_CONFIG_SAVE_RETRIES; retries++)
    {
        // send to queue
        if (xQueueSend(control_input_queue, (void*)&message, pdMS_TO_TICKS(100)) == pdPASS)
        {
            // all good
            return;
        }

        ESP_LOGW(TAG, "control_set_config_item_string queue send retry");            
    }

    ESP_LOGE(TAG, "control_set_config_item_string queue send failed!");  
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      
* NOTES:       
*****************************************************************************/
uint32_t control_get_config_item_int(uint32_t item)
{
    uint32_t value = 0;

    switch (item)
    {
        case CONFIG_ITEM_BT_MODE:
        {
            value = ControlData.ConfigData.BTConfig.BTMode;
        } break;

        case CONFIG_ITEM_MV_CHOC_ENABLE:
        {
            value = ControlData.ConfigData.BTConfig.BTClientMvaveChocolateEnable;
        } break;

        case CONFIG_ITEM_XV_MD1_ENABLE:
        {
            value = ControlData.ConfigData.BTConfig.BTClientXviveMD1Enable;
        } break;

        case CONFIG_ITEM_CUSTOM_BT_ENABLE:
        {
            value = ControlData.ConfigData.BTConfig.BTClientCustomEnable;
        } break;
        
        case CONFIG_ITEM_MIDI_ENABLE:
        {
            value = ControlData.ConfigData.MidiConfig.MidiSerialEnable;
        } break;

        case CONFIG_ITEM_MIDI_CHANNEL:
        {
            value = ControlData.ConfigData.MidiConfig.MidiChannel;
        } break;

        case CONFIG_ITEM_TOGGLE_BYPASS:
        {
            value = ControlData.ConfigData.GeneralConfig.GeneralDoublePressToggleBypass;
        } break;

        case CONFIG_ITEM_LOOP_AROUND:
        {
            value = ControlData.ConfigData.GeneralConfig.GeneralLoopAround;
        } break;

        case CONFIG_ITEM_FOOTSWITCH_MODE:
        {
            value = ControlData.ConfigData.FootSwitchConfig.FootswitchMode;
        } break;

        case CONFIG_ITEM_ENABLE_BT_MIDI_CC:
        {
            value = ControlData.ConfigData.MidiConfig.EnableBTmidiCC;
        } break;

        case CONFIG_ITEM_MIDI_FEEDBACK_ENABLE:
        {
            value = ControlData.ConfigData.MidiConfig.MidiFeedbackEnable;
        } break;

        case CONFIG_ITEM_WIFI_MODE:
        {
            value = ControlData.ConfigData.WiFiConfig.WiFiMode;
        } break;

        case CONFIG_ITEM_SCREEN_ROTATION:
        {
            value = ControlData.ConfigData.GeneralConfig.GeneralScreenRotation;
        } break;

        case CONFIG_ITEM_SAVE_PRESET_TO_SLOT:
        {
            value = ControlData.ConfigData.GeneralConfig.GeneralSavePresetToSlot;
        } break;

        case CONFIG_ITEM_ENABLE_HIGHER_TOUCH_SENS:
        {
            value = ControlData.ConfigData.GeneralConfig.GeneralEnableTouchHigherSensitivity;
        } break;

        case CONFIG_ITEM_DISABLE_BPM_FLASHER:
        {
            value = ControlData.ConfigData.GeneralConfig.GeneralHideBPM;
        } break;
        
        case CONFIG_ITEM_TONE_SYNC:
        {
            value = ControlData.ConfigData.GeneralConfig.GeneralToneSync;
        } break;

        case CONFIG_ITEM_WIFI_TX_POWER:
        {
            value = ControlData.ConfigData.WiFiConfig.WifiTxPower;
        } break;
        
        case CONFIG_ITEM_EXT_FOOTSW_PRESET_LAYOUT:
        {
            value = ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchPresetLayout;
        } break;

        case CONFIG_ITEM_EXT_FOOTSW_EFFECT1_SW:
        {
            value = ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[0].Switch;
        } break;

        case CONFIG_ITEM_EXT_FOOTSW_EFFECT1_CC:
        {
            value = ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[0].CC;
        } break;

        case CONFIG_ITEM_EXT_FOOTSW_EFFECT1_VAL1:
        {
            value = ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[0].Value_1;
        } break;

        case CONFIG_ITEM_EXT_FOOTSW_EFFECT1_VAL2:
        {
            value = ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[0].Value_2;
        } break;

        case CONFIG_ITEM_EXT_FOOTSW_EFFECT2_SW:
        {
            value = ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[1].Switch;
        } break;

        case CONFIG_ITEM_EXT_FOOTSW_EFFECT2_CC:
        {
            value = ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[1].CC;
        } break;

        case CONFIG_ITEM_EXT_FOOTSW_EFFECT2_VAL1:
        {
            value = ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[1].Value_1;
        } break;

        case CONFIG_ITEM_EXT_FOOTSW_EFFECT2_VAL2:
        {
            value = ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[1].Value_2;
        } break;

        case CONFIG_ITEM_EXT_FOOTSW_EFFECT3_SW:
        {
            value = ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[2].Switch;
        } break;

        case CONFIG_ITEM_EXT_FOOTSW_EFFECT3_CC:
        {
            value = ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[2].CC;
        } break;

        case CONFIG_ITEM_EXT_FOOTSW_EFFECT3_VAL1:
        {
            value = ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[2].Value_1;
        } break;

        case CONFIG_ITEM_EXT_FOOTSW_EFFECT3_VAL2:
        {
            value = ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[2].Value_2;
        } break;

        case CONFIG_ITEM_EXT_FOOTSW_EFFECT4_SW:
        {
            value = ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[3].Switch;
        } break;

        case CONFIG_ITEM_EXT_FOOTSW_EFFECT4_CC:
        {
            value = ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[3].CC;
        } break;

        case CONFIG_ITEM_EXT_FOOTSW_EFFECT4_VAL1:
        {
            value = ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[3].Value_1;
        } break;

        case CONFIG_ITEM_EXT_FOOTSW_EFFECT4_VAL2:
        {
            value = ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[3].Value_2;
        } break;

        case CONFIG_ITEM_EXT_FOOTSW_EFFECT5_SW:
        {
            value = ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[4].Switch;
        } break;

        case CONFIG_ITEM_EXT_FOOTSW_EFFECT5_CC:
        {
            value = ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[4].CC;
        } break;

        case CONFIG_ITEM_EXT_FOOTSW_EFFECT5_VAL1:
        {
            value = ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[4].Value_1;
        } break;

        case CONFIG_ITEM_EXT_FOOTSW_EFFECT5_VAL2:
        {
            value = ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[4].Value_2;
        } break;

        case CONFIG_ITEM_EXT_FOOTSW_EFFECT6_SW:
        {
            value = ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[5].Switch;
        } break;

        case CONFIG_ITEM_EXT_FOOTSW_EFFECT6_CC:
        {
            value = ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[5].CC;
        } break;
        
        case CONFIG_ITEM_EXT_FOOTSW_EFFECT6_VAL1:
        {
            value = ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[5].Value_1;
        } break;

        case CONFIG_ITEM_EXT_FOOTSW_EFFECT6_VAL2:
        {
            value = ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[5].Value_2;
        } break;

        case CONFIG_ITEM_EXT_FOOTSW_EFFECT7_SW:
        {
            value = ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[6].Switch;
        } break;

        case CONFIG_ITEM_EXT_FOOTSW_EFFECT7_CC:
        {
            value = ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[6].CC;
        } break;

        case CONFIG_ITEM_EXT_FOOTSW_EFFECT7_VAL1:
        {
            value = ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[6].Value_1;
        } break;

        case CONFIG_ITEM_EXT_FOOTSW_EFFECT7_VAL2:
        {
            value = ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[6].Value_2;
        } break;

        case CONFIG_ITEM_EXT_FOOTSW_EFFECT8_SW:
        {
            value = ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[7].Switch;
        } break;

        case CONFIG_ITEM_EXT_FOOTSW_EFFECT8_CC:
        {
            value = ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[7].CC;
        } break;

        case CONFIG_ITEM_EXT_FOOTSW_EFFECT8_VAL1:
        {
            value = ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[7].Value_1;
        } break;

        case CONFIG_ITEM_EXT_FOOTSW_EFFECT8_VAL2:
        {
            value = ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[7].Value_2;
        } break;

        case CONFIG_ITEM_INT_FOOTSW_EFFECT1_SW:
        {
            value = ControlData.ConfigData.FootSwitchConfig.InternalFootswitchEffectConfig[0].Switch;
        } break;

        case CONFIG_ITEM_INT_FOOTSW_EFFECT1_CC:
        {
            value = ControlData.ConfigData.FootSwitchConfig.InternalFootswitchEffectConfig[0].CC;
        } break;

        case CONFIG_ITEM_INT_FOOTSW_EFFECT1_VAL1:
        {
            value = ControlData.ConfigData.FootSwitchConfig.InternalFootswitchEffectConfig[0].Value_1;
        } break;

        case CONFIG_ITEM_INT_FOOTSW_EFFECT1_VAL2:
        {
            value = ControlData.ConfigData.FootSwitchConfig.InternalFootswitchEffectConfig[0].Value_2;
        } break;

        case CONFIG_ITEM_INT_FOOTSW_EFFECT2_SW:
        {
            value = ControlData.ConfigData.FootSwitchConfig.InternalFootswitchEffectConfig[1].Switch;
        } break;

        case CONFIG_ITEM_INT_FOOTSW_EFFECT2_CC:
        {
            value = ControlData.ConfigData.FootSwitchConfig.InternalFootswitchEffectConfig[1].CC;
        } break;

        case CONFIG_ITEM_INT_FOOTSW_EFFECT2_VAL1:
        {
            value = ControlData.ConfigData.FootSwitchConfig.InternalFootswitchEffectConfig[1].Value_1;
        } break;

        case CONFIG_ITEM_INT_FOOTSW_EFFECT2_VAL2:
        {
            value = ControlData.ConfigData.FootSwitchConfig.InternalFootswitchEffectConfig[1].Value_2;
        } break;

        case CONFIG_ITEM_INT_FOOTSW_EFFECT3_SW:
        {
            value = ControlData.ConfigData.FootSwitchConfig.InternalFootswitchEffectConfig[2].Switch;
        } break;

        case CONFIG_ITEM_INT_FOOTSW_EFFECT3_CC:
        {
            value = ControlData.ConfigData.FootSwitchConfig.InternalFootswitchEffectConfig[2].CC;
        } break;

        case CONFIG_ITEM_INT_FOOTSW_EFFECT3_VAL1:
        {
            value = ControlData.ConfigData.FootSwitchConfig.InternalFootswitchEffectConfig[2].Value_1;
        } break;

        case CONFIG_ITEM_INT_FOOTSW_EFFECT3_VAL2:
        {
            value = ControlData.ConfigData.FootSwitchConfig.InternalFootswitchEffectConfig[2].Value_2;
        } break;

        case CONFIG_ITEM_INT_FOOTSW_EFFECT4_SW:
        {
            value = ControlData.ConfigData.FootSwitchConfig.InternalFootswitchEffectConfig[3].Switch;
        } break;

        case CONFIG_ITEM_INT_FOOTSW_EFFECT4_CC:
        {
            value = ControlData.ConfigData.FootSwitchConfig.InternalFootswitchEffectConfig[3].CC;
        } break;

        case CONFIG_ITEM_INT_FOOTSW_EFFECT4_VAL1:
        {
            value = ControlData.ConfigData.FootSwitchConfig.InternalFootswitchEffectConfig[3].Value_1;
        } break;

        case CONFIG_ITEM_INT_FOOTSW_EFFECT4_VAL2:
        {
            value = ControlData.ConfigData.FootSwitchConfig.InternalFootswitchEffectConfig[3].Value_2;
        } break;

        case CONFIG_ITEM_INT_LCD_PANEL_PIXEL_CLOCK:
        {
            value = (uint32_t)ControlData.ConfigData.LCDPanelConfig.PixelClock;
        } break;

        case CONFIG_ITEM_INT_LCD_PANEL_PORCH:
        {
            value = (uint32_t)ControlData.ConfigData.LCDPanelConfig.Porch;
        } break;

        case CONFIG_ITEM_SX1509_ADDRESS:
        {
            value = ControlData.ConfigData.SX1509Address;
        } break;

        default:
        {
            ESP_LOGE(TAG, "Unknown/Invalid int parameter item %d", (int)item);            
        } break;
    }

    return value;
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      
* NOTES:       
*****************************************************************************/
void control_get_config_item_string(uint32_t item, char* name)
{
    switch (item)
    {
        case CONFIG_ITEM_BT_CUSTOM_NAME:
        {
            strncpy(name, ControlData.ConfigData.BTConfig.BTClientCustomName, MAX_BT_CUSTOM_NAME - 1);
            name[MAX_BT_CUSTOM_NAME - 1] = 0;
        } break;

        case CONFIG_ITEM_WIFI_SSID:
        {
            strncpy(name, ControlData.ConfigData.WiFiConfig.WifiSSID, MAX_WIFI_SSID_PW - 1);
            name[MAX_WIFI_SSID_PW - 1] = 0;
        } break;

        case CONFIG_ITEM_WIFI_PASSWORD:
        {
            strncpy(name, ControlData.ConfigData.WiFiConfig.WifiPassword, MAX_WIFI_SSID_PW - 1);
            name[MAX_WIFI_SSID_PW - 1] = 0;            
        } break;

        case CONFIG_ITEM_MDNS_NAME:
        {
            strncpy(name, ControlData.ConfigData.WiFiConfig.MDNSName, MAX_MDNS_NAME - 1);
            name[MAX_MDNS_NAME - 1] = 0;            
        } break;

        case CONFIG_ITEM_BT_PERIPHERAL_NAME:
        {
            strncpy(name, ControlData.ConfigData.BTConfig.BTPeripheralName, MAX_BT_PERIPHERAL_NAME - 1);
            name[MAX_BT_PERIPHERAL_NAME - 1] = 0;
        } break;

        default:
        {
            ESP_LOGE(TAG, "Unknown/Invalid string parameter item %d", (int)item);            
        } break;
    }
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      
* NOTES:       
*****************************************************************************/
void control_set_preset_order(uint8_t* order)
{
    if (!is_order_usable(order))
    {
        ESP_LOGW(TAG, "Preset order rejected");
        return;
    }

    for (uint8_t index = 0; index < usb_get_max_presets_for_connected_modeller(); index++)
    {
        ControlData.ConfigData.PresetOrderMappingConfig.PresetOrder[index] = order[index];
    }

    // update UI
    UI_SetPresetLabel(PresetIndexForOrderValue(ControlData.PresetIndex), ControlData.PresetNames[ControlData.PresetIndex]);
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      
* NOTES:       
*****************************************************************************/
uint8_t* control_get_preset_order(void)
{
    return ControlData.ConfigData.PresetOrderMappingConfig.PresetOrder;
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      
* NOTES:       
*****************************************************************************/
void control_set_pc_map(uint8_t* map)
{
    for (uint8_t index = 0; index < MAX_PC_MAP; index++)
    {
        ControlData.ConfigData.PCMapConfig.PCMap[index] = map[index];
    }
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      
* NOTES:       
*****************************************************************************/
uint8_t* control_get_pc_map(void)
{
    return ControlData.ConfigData.PCMapConfig.PCMap;
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      
* NOTES:       
*****************************************************************************/
void control_set_sync_complete(void)
{
    if (!ControlData.SyncComplete)
    {
        ControlData.SyncComplete = 1;
        midi_feedback_request_snapshot();
    }
}

void control_reset_sync_complete(void)
{
    ControlData.SyncComplete = 0;
    midi_feedback_clear_pending_sources();
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      
* NOTES:       
*****************************************************************************/
uint8_t control_get_sync_complete(void)
{
    return ControlData.SyncComplete;
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      none
* NOTES:       none
****************************************************************************/
static uint8_t PresetIndexForOrderValue(uint8_t value)
{
    for (uint8_t i = 0; i < usb_get_max_presets_for_connected_modeller(); i++)
    {
        if (ControlData.ConfigData.PresetOrderMappingConfig.PresetOrder[i] == value)
        {
            return i;
        }
    }
    return -1;
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      none
* NOTES:       none
****************************************************************************/
static esp_err_t LoadUserConfigItem(void* item, size_t item_length, char* key)
{
    esp_err_t err;
    nvs_handle_t my_handle;
    esp_err_t result = ESP_FAIL;
    size_t required_size;

    ESP_LOGI(TAG, "LoadUserConfigItem %s Length: %d", key, (int)item_length);

    // open storage
    err = nvs_open("storage", NVS_READWRITE, &my_handle);

    if (err == ESP_OK) 
    {
        // read data
        required_size = item_length;
        err = nvs_get_blob(my_handle, key, (void*)item, &required_size);

        switch (err) 
        {
            case ESP_OK:
            {
                // close
                nvs_close(my_handle);

                ESP_LOGI(TAG, "LoadUserConfigItem OK");

                result = ESP_OK;
            } break;
            
            case ESP_ERR_NVS_NOT_FOUND:
            {
                ESP_LOGW(TAG, "LoadUserConfigItem not found");
                result = err;

                // close
                nvs_close(my_handle);
            } break;
            
            default:
            {
                ESP_LOGE(TAG, "LoadUserConfigItem Error (%s)", esp_err_to_name(err));

                // close
                nvs_close(my_handle);
            } break;
        }
    }
    else
    {
        ESP_LOGE(TAG, "LoadUserConfigItem failed to open nvs");
    }

    return result;
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      none
* NOTES:       none
****************************************************************************/
static esp_err_t SaveUserConfigItem(void* item, size_t item_length, char* key)
{
    esp_err_t err;
    nvs_handle_t my_handle;
    esp_err_t result = ESP_FAIL;
    size_t required_size;

    ESP_LOGI(TAG, "SaveUserConfigItem %s Length: %d", key, (int)item_length);

    // open storage
    err = nvs_open("storage", NVS_READWRITE, &my_handle);

    if (err == ESP_OK) 
    {
        // read data
        required_size = item_length;
        err = nvs_set_blob(my_handle, key, (void*)item, required_size);

        switch (err) 
        {
            case ESP_OK:
            {
                result = nvs_commit(my_handle);

                // close
                nvs_close(my_handle);

                ESP_LOGI(TAG, "SaveUserConfigItem %s", esp_err_to_name(result));
            } break;
            
            case ESP_ERR_NVS_NOT_FOUND:
            {
                ESP_LOGE(TAG, "SaveUserConfigItem Not found: %s", key);

                // close
                nvs_close(my_handle);
            } break;
            
            default:
            {
                ESP_LOGE(TAG, "SaveUserConfigItem Error (%s)", esp_err_to_name(err));

                // close
                nvs_close(my_handle);
            } break;
        }
    }
    else
    {
        ESP_LOGE(TAG, "SaveUserConfigItem failed to open nvs");
    }

    return result;
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      none
* NOTES:       none
****************************************************************************/
static uint8_t MigrateUserData(void)
{
    esp_err_t err;
    nvs_handle_t my_handle;
    size_t required_size;
    nvs_type_t out_type;
    tLegacyConfigData* LegacyConfigData;

    ESP_LOGI(TAG, "Checking MigrateUserData");

    // open storage
    err = nvs_open("storage", NVS_READWRITE, &my_handle);

    if (err == ESP_OK) 
    {
        // check if we have legacy config
        if (nvs_find_key(my_handle, NVS_USERDATA_NAME, &out_type) == ESP_OK)
        {
            required_size = sizeof(tLegacyConfigData);

            // allocate temp space for legacy config
            LegacyConfigData = heap_caps_malloc(required_size, MALLOC_CAP_SPIRAM);

            if (LegacyConfigData == NULL)
            {
                ESP_LOGE(TAG, "Checking MigrateUserData malloc failed!");
                nvs_close(my_handle);
                return 0;
            }

            memset((void*)LegacyConfigData, 0, required_size);

            // read data            
            bool is_read = nvs_get_blob(my_handle, NVS_USERDATA_NAME, (void*)LegacyConfigData, &required_size) == ESP_OK;
            if (is_read)
            {
                ESP_LOGI(TAG, "Legacy config migration");

                // BT
                ControlData.ConfigData.BTConfig.BTMode = LegacyConfigData->BTMode;
                ControlData.ConfigData.BTConfig.BTClientMvaveChocolateEnable = LegacyConfigData->BTClientMvaveChocolateEnable;
                ControlData.ConfigData.BTConfig.BTClientXviveMD1Enable = LegacyConfigData->BTClientXviveMD1Enable;
                ControlData.ConfigData.BTConfig.BTClientCustomEnable = LegacyConfigData->BTClientCustomEnable;
                memcpy((void*)ControlData.ConfigData.BTConfig.BTClientCustomName, LegacyConfigData->BTClientCustomName, MAX_BT_CUSTOM_NAME);
                
                // midi
                ControlData.ConfigData.MidiConfig.MidiSerialEnable = LegacyConfigData->MidiSerialEnable;
                ControlData.ConfigData.MidiConfig.EnableBTmidiCC = LegacyConfigData->EnableBTmidiCC;
                ControlData.ConfigData.MidiConfig.MidiChannel = LegacyConfigData->MidiChannel;

                // general
                ControlData.ConfigData.GeneralConfig.GeneralDoublePressToggleBypass = LegacyConfigData->GeneralDoublePressToggleBypass;
                ControlData.ConfigData.GeneralConfig.GeneralScreenRotation = LegacyConfigData->GeneralScreenRotation;
                ControlData.ConfigData.GeneralConfig.GeneralLoopAround = LegacyConfigData->GeneralLoopAround;
                ControlData.ConfigData.GeneralConfig.GeneralSavePresetToSlot = LegacyConfigData->GeneralSavePresetToSlot;
                ControlData.ConfigData.GeneralConfig.GeneralEnableTouchHigherSensitivity = 0;
                ControlData.ConfigData.GeneralConfig.GeneralHideBPM = 0;
                
                // WiFi
                ControlData.ConfigData.WiFiConfig.WiFiMode = LegacyConfigData->WiFiMode;
                ControlData.ConfigData.WiFiConfig.WifiTxPower = LegacyConfigData->WifiTxPower;
                memcpy((void*)ControlData.ConfigData.WiFiConfig.WifiSSID, (void*)LegacyConfigData->WifiSSID, MAX_WIFI_SSID_PW);
                memcpy((void*)ControlData.ConfigData.WiFiConfig.WifiPassword, (void*)LegacyConfigData->WifiPassword, MAX_WIFI_SSID_PW);
                memcpy((void*)ControlData.ConfigData.WiFiConfig.MDNSName, (void*)LegacyConfigData->MDNSName, MAX_MDNS_NAME);

                // Footswitch
                ControlData.ConfigData.FootSwitchConfig.FootswitchMode = LegacyConfigData->FootswitchMode;
                ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchPresetLayout = LegacyConfigData->ExternalFootswitchPresetLayout;
                memcpy((void*)ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig, (void*)LegacyConfigData->ExternalFootswitchEffectConfig, sizeof(ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig));
                ControlData.ConfigData.FootSwitchConfig.InternalFootswitchPresetLayout = LegacyConfigData->InternalFootswitchPresetLayout;
                memcpy((void*)ControlData.ConfigData.FootSwitchConfig.InternalFootswitchEffectConfig, (void*)LegacyConfigData->InternalFootswitchEffectConfig, sizeof(ControlData.ConfigData.FootSwitchConfig.InternalFootswitchEffectConfig));

                // preset order mapping
                // start with 1:1 mapping
                for (uint32_t loop = 0; loop < MAX_SUPPORTED_PRESETS; loop++)
                {
                    ControlData.ConfigData.PresetOrderMappingConfig.PresetOrder[loop] = loop;
                }

                // copy in legacy config
                memcpy((void*)ControlData.ConfigData.PresetOrderMappingConfig.PresetOrder, (void*)LegacyConfigData->PresetOrder, LEGACY_CONFIG_USER_COUNT);

                // skins
                for (uint8_t loop = 0; loop < LEGACY_CONFIG_USER_COUNT; loop++)
                {
                    ControlData.ConfigData.SkinConfig.SkinIndex[loop] = LegacyConfigData->UserData[loop].SkinIndex;
                }
            }

            // the old data may only go when the new one is stored
            if (is_read && (SaveUserData() == ESP_OK))
            {
                nvs_erase_key(my_handle, NVS_USERDATA_NAME);
                nvs_commit(my_handle);
            }
            else
            {
                ESP_LOGE(TAG, "Legacy config not migrated, trying again at the next start");
            }
            nvs_close(my_handle);

            // delete temp memory
            heap_caps_free(LegacyConfigData);

            // debug
            //DumpUserConfig();
        }     
        else
        {
            ESP_LOGI(TAG, "No legacy config found, skipping migration");
            nvs_close(my_handle);
            return 0;
        }
    } 

    return 1;
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      none
* NOTES:       none
****************************************************************************/
static esp_err_t SaveUserData(void)
{
    ESP_LOGI(TAG, "Writing User Data");

    esp_err_t result = ESP_OK;

    // save each config item
    result |= SaveUserConfigItem((void*)&ControlData.ConfigData.BTConfig, sizeof(ControlData.ConfigData.BTConfig), NVS_USERDATA_BT_CONF);
    result |= SaveUserConfigItem((void*)&ControlData.ConfigData.MidiConfig, sizeof(ControlData.ConfigData.MidiConfig), NVS_USERDATA_SMIDI_CONF);
    result |= SaveUserConfigItem((void*)&ControlData.ConfigData.GeneralConfig, sizeof(ControlData.ConfigData.GeneralConfig), NVS_USERDATA_GENERAL_CONF);
    result |= SaveUserConfigItem((void*)&ControlData.ConfigData.WiFiConfig, sizeof(ControlData.ConfigData.WiFiConfig), NVS_USERDATA_WIFI_CONF);
    result |= SaveUserConfigItem((void*)&ControlData.ConfigData.FootSwitchConfig, sizeof(ControlData.ConfigData.FootSwitchConfig), NVS_USERDATA_FOOTSW_CONF);
    result |= SaveUserConfigItem((void*)&ControlData.ConfigData.PresetOrderMappingConfig, sizeof(ControlData.ConfigData.PresetOrderMappingConfig), NVS_USERDATA_PRESET_ORDER_CONF);
    result |= SaveUserConfigItem((void*)&ControlData.ConfigData.SkinConfig, sizeof(ControlData.ConfigData.SkinConfig), NVS_USERDATA_SKIN_CONF);
    result |= SaveUserConfigItem((void*)&ControlData.ConfigData.PCMapConfig.PCMap, sizeof(ControlData.ConfigData.PCMapConfig.PCMap), NVS_USERDATA_PC_MAP_CONF);
    result |= SaveUserConfigItem((void*)&ControlData.ConfigData.LCDPanelConfig, sizeof(ControlData.ConfigData.LCDPanelConfig), NVS_USERDATA_LCD_PANEL_CONF);
    result |= SaveUserConfigItem((void*)&ControlData.ConfigData.SX1509Address, sizeof(ControlData.ConfigData.SX1509Address), NVS_USERDATA_SX1509_ADDRESS);
    
    return (result == ESP_OK) ? ESP_OK : ESP_FAIL;
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      none
* NOTES:       none
****************************************************************************/
static void LoadOrStoreDefault(void* item, size_t item_length, char* key)
{
    // after any other error the stored settings may still be good, so they stay
    if (LoadUserConfigItem(item, item_length, key) == ESP_ERR_NVS_NOT_FOUND)
    {
        SaveUserConfigItem(item, item_length, key);
    }
}

static uint8_t LoadUserData(void)
{
    uint8_t reset_order = 0;
    uint32_t loop;

    // load each config item
    // Bluetooth
    LoadOrStoreDefault((void*)&ControlData.ConfigData.BTConfig, sizeof(ControlData.ConfigData.BTConfig), NVS_USERDATA_BT_CONF);

    // Midi
    LoadOrStoreDefault((void*)&ControlData.ConfigData.MidiConfig, sizeof(ControlData.ConfigData.MidiConfig), NVS_USERDATA_SMIDI_CONF);

    // General
    LoadOrStoreDefault((void*)&ControlData.ConfigData.GeneralConfig, sizeof(ControlData.ConfigData.GeneralConfig), NVS_USERDATA_GENERAL_CONF);

    // WiFi
    LoadOrStoreDefault((void*)&ControlData.ConfigData.WiFiConfig, sizeof(ControlData.ConfigData.WiFiConfig), NVS_USERDATA_WIFI_CONF);

    // Footswitch
    LoadOrStoreDefault((void*)&ControlData.ConfigData.FootSwitchConfig, sizeof(ControlData.ConfigData.FootSwitchConfig), NVS_USERDATA_FOOTSW_CONF);

    // Preset order mapping
    LoadOrStoreDefault((void*)&ControlData.ConfigData.PresetOrderMappingConfig, sizeof(ControlData.ConfigData.PresetOrderMappingConfig), NVS_USERDATA_PRESET_ORDER_CONF);

    // Skin config
    LoadOrStoreDefault((void*)&ControlData.ConfigData.SkinConfig, sizeof(ControlData.ConfigData.SkinConfig), NVS_USERDATA_SKIN_CONF);
        
    // PC mapping
    LoadOrStoreDefault((void*)&ControlData.ConfigData.PCMapConfig.PCMap, sizeof(ControlData.ConfigData.PCMapConfig.PCMap), NVS_USERDATA_PC_MAP_CONF);

    // LCD panel config
    LoadOrStoreDefault((void*)&ControlData.ConfigData.LCDPanelConfig, sizeof(ControlData.ConfigData.LCDPanelConfig), NVS_USERDATA_LCD_PANEL_CONF);

    LoadOrStoreDefault((void*)&ControlData.ConfigData.SX1509Address, sizeof(ControlData.ConfigData.SX1509Address), NVS_USERDATA_SX1509_ADDRESS);

    if (!SX1509_IsAddressValid(ControlData.ConfigData.SX1509Address))
    {
        ESP_LOGW(TAG, "Config SX1509 I2C address invalid");
        ControlData.ConfigData.SX1509Address = SX1509_ADDRESS_DEFAULT;
        SaveUserConfigItem((void*)&ControlData.ConfigData.SX1509Address, sizeof(ControlData.ConfigData.SX1509Address), NVS_USERDATA_SX1509_ADDRESS);
    }

    
    // perform sanity check on values
    if (ControlData.ConfigData.BTConfig.BTMode > BT_MODE_PERIPHERAL)
    {
        ESP_LOGW(TAG, "Config BTMode invalid");
        ControlData.ConfigData.BTConfig.BTMode = BT_MODE_CENTRAL;
        SaveUserConfigItem((void*)&ControlData.ConfigData.BTConfig, sizeof(ControlData.ConfigData.BTConfig), NVS_USERDATA_BT_CONF);
    }

    if (ControlData.ConfigData.MidiConfig.MidiChannel > 16)
    {
        ESP_LOGW(TAG, "Config MidiChannel invalid");
        ControlData.ConfigData.MidiConfig.MidiChannel = 1;
        SaveUserConfigItem((void*)&ControlData.ConfigData.MidiConfig, sizeof(ControlData.ConfigData.MidiConfig), NVS_USERDATA_SMIDI_CONF);
    }

    if (ControlData.ConfigData.FootSwitchConfig.FootswitchMode != FOOTSWITCH_LAYOUT_DISABLED)
    {
#ifdef DIRECT_GPIO_SWITCHES
        if (ControlData.ConfigData.FootSwitchConfig.FootswitchMode > FOOTSWITCH_LAYOUT_1X4)
#else
        if (ControlData.ConfigData.FootSwitchConfig.FootswitchMode >= FOOTSWITCH_LAYOUT_LAST)
#endif
        {
            ESP_LOGW(TAG, "Config Footswitch mode invalid");
            ControlData.ConfigData.FootSwitchConfig.FootswitchMode = FOOTSWITCH_LAYOUT_1X2;
            SaveUserConfigItem((void*)&ControlData.ConfigData.FootSwitchConfig, sizeof(ControlData.ConfigData.FootSwitchConfig), NVS_USERDATA_FOOTSW_CONF);
        }
    }

    if (ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchPresetLayout != FOOTSWITCH_LAYOUT_DISABLED)
    {
        if (ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchPresetLayout >= FOOTSWITCH_LAYOUT_LAST) 
        {
            ESP_LOGW(TAG, "Config External Footswitch preset layout invalid");
            ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchPresetLayout = FOOTSWITCH_LAYOUT_1X4;
            SaveUserConfigItem((void*)&ControlData.ConfigData.FootSwitchConfig, sizeof(ControlData.ConfigData.FootSwitchConfig), NVS_USERDATA_FOOTSW_CONF);
        }
    }

    if (ControlData.ConfigData.FootSwitchConfig.InternalFootswitchPresetLayout != FOOTSWITCH_LAYOUT_DISABLED)
    {
        if (ControlData.ConfigData.FootSwitchConfig.InternalFootswitchPresetLayout >= FOOTSWITCH_LAYOUT_LAST) 
        {
            ESP_LOGW(TAG, "Config Internal Footswitch preset layout invalid");
            ControlData.ConfigData.FootSwitchConfig.InternalFootswitchPresetLayout = FOOTSWITCH_LAYOUT_1X4;
            SaveUserConfigItem((void*)&ControlData.ConfigData.FootSwitchConfig, sizeof(ControlData.ConfigData.FootSwitchConfig), NVS_USERDATA_FOOTSW_CONF);
        }
    }
    
    if ((ControlData.ConfigData.LCDPanelConfig.PixelClock < LCD_PANEL_CONFIG_PIXEL_CLOCK_MIN) || (ControlData.ConfigData.LCDPanelConfig.PixelClock > LCD_PANEL_CONFIG_PIXEL_CLOCK_MAX)
      || (ControlData.ConfigData.LCDPanelConfig.Porch < LCD_PANEL_CONFIG_PORCH_MIN) || (ControlData.ConfigData.LCDPanelConfig.Porch > LCD_PANEL_CONFIG_PORCH_MAX))
    {
        // set default
        ESP_LOGW(TAG, "Config LCD Panel invalid");
        ControlData.ConfigData.LCDPanelConfig.PixelClock = LCD_PANEL_CONFIG_PIXEL_CLOCK_DEFAULT;
        ControlData.ConfigData.LCDPanelConfig.Porch = LCD_PANEL_CONFIG_PORCH_DEFAULT;

        SaveUserConfigItem((void*)&ControlData.ConfigData.LCDPanelConfig, sizeof(ControlData.ConfigData.LCDPanelConfig), NVS_USERDATA_LCD_PANEL_CONF);
    }

    if (ControlData.ConfigData.GeneralConfig.GeneralToneSync >= TONE_SYNC_LAST)
    {
        ESP_LOGW(TAG, "Config tone sync invalid");
        ControlData.ConfigData.GeneralConfig.GeneralToneSync = TONE_SYNC_ASK;
        SaveUserConfigItem((void*)&ControlData.ConfigData.GeneralConfig, sizeof(ControlData.ConfigData.GeneralConfig), NVS_USERDATA_GENERAL_CONF);
    }

    // check the preset order
    reset_order = !is_order_usable(ControlData.ConfigData.PresetOrderMappingConfig.PresetOrder);
    for (loop = 0; loop < MAX_SUPPORTED_PRESETS; loop++)
    {
        // check for any invalid values
        if (ControlData.ConfigData.PresetOrderMappingConfig.PresetOrder[loop] >= MAX_SUPPORTED_PRESETS)
        {
            reset_order = 1;
            break;
        }
    }

    if (reset_order)
    {
        ESP_LOGW(TAG, "Repairing preset layout");

        // fix corrupted preset order
        for (loop = 0; loop < MAX_SUPPORTED_PRESETS; loop++)
        {
            ControlData.ConfigData.PresetOrderMappingConfig.PresetOrder[loop] = loop;
        }

        SaveUserConfigItem((void*)&ControlData.ConfigData.PresetOrderMappingConfig, sizeof(ControlData.ConfigData.PresetOrderMappingConfig), NVS_USERDATA_PRESET_ORDER_CONF);
    }

    preset_favorites_load();
    ui_language_load();
    tone_scenes_load();
    setlist_load();
    tone_backup_load();
    tone_origin_load();
    skin_choice_load();
    tone_memory_load();
    solo_boost_load();
    event_log_load();
    if (restart_reason_get() != RESTART_NORMAL)
    {
        event_log_add((restart_reason_get() == RESTART_POWER) ? LOG_RESTART_POWER : LOG_RESTART_ERROR, restart_reason_get_code());
    }
    event_log_save();

    char build[32];
    snprintf(build, sizeof(build), "%.15s %.15s", esp_app_get_description()->version, esp_app_get_elf_sha256_str());
    crash_record_load(build);

    // show the config
    DumpUserConfig();

    return 1;
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      none
* NOTES:       none
****************************************************************************/
static void DumpUserConfig(void)
{
    ESP_LOGI(TAG, "Config BT Mode: %d", (int)ControlData.ConfigData.BTConfig.BTMode);
    ESP_LOGI(TAG, "Config BT Mvave Choc: %d", (int)ControlData.ConfigData.BTConfig.BTClientMvaveChocolateEnable);
    ESP_LOGI(TAG, "Config BT Xvive MD1: %d", (int)ControlData.ConfigData.BTConfig.BTClientXviveMD1Enable);
    ESP_LOGI(TAG, "Config BT Custom Client Enable: %d", (int)ControlData.ConfigData.BTConfig.BTClientCustomEnable);
    ESP_LOGI(TAG, "Config BT Custom Client Name: %s", ControlData.ConfigData.BTConfig.BTClientCustomName);
    ESP_LOGI(TAG, "Config BT Peripheral Name: %s", ControlData.ConfigData.BTConfig.BTPeripheralName);
    ESP_LOGI(TAG, "Config Midi enable: %d", (int)ControlData.ConfigData.MidiConfig.MidiSerialEnable);
    ESP_LOGI(TAG, "Config Midi channel: %d", (int)ControlData.ConfigData.MidiConfig.MidiChannel);
    ESP_LOGI(TAG, "Config Toggle bypass: %d", (int)ControlData.ConfigData.GeneralConfig.GeneralDoublePressToggleBypass);
    ESP_LOGI(TAG, "Config Loop around: %d", (int)ControlData.ConfigData.GeneralConfig.GeneralLoopAround);
    ESP_LOGI(TAG, "Config Footswitch Mode: %d", (int)ControlData.ConfigData.FootSwitchConfig.FootswitchMode);
    ESP_LOGI(TAG, "Config EnableBTmidiCC Mode: %d", (int)ControlData.ConfigData.MidiConfig.EnableBTmidiCC);
    ESP_LOGI(TAG, "Config WiFi Mode: %d", (int)ControlData.ConfigData.WiFiConfig.WiFiMode);
    ESP_LOGI(TAG, "Config WiFi SSID: %s", ControlData.ConfigData.WiFiConfig.WifiSSID);
    ESP_LOGI(TAG, "Config WiFi Password: <hidden>");
    ESP_LOGI(TAG, "Config MDNS name: %s", ControlData.ConfigData.WiFiConfig.MDNSName);
    ESP_LOGI(TAG, "Config WiFi TX Power: %d", ControlData.ConfigData.WiFiConfig.WifiTxPower);
    ESP_LOGI(TAG, "Config Screen Rotation: %d", (int)ControlData.ConfigData.GeneralConfig.GeneralScreenRotation);
    ESP_LOGI(TAG, "Config Save preset to slot: %d", (int)ControlData.ConfigData.GeneralConfig.GeneralSavePresetToSlot);
    ESP_LOGI(TAG, "Config Ext Footsw Prst Layout: %d", (int)ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchPresetLayout);
    ESP_LOGI(TAG, "Config Higher Touch Sense: %d", (int)ControlData.ConfigData.GeneralConfig.GeneralEnableTouchHigherSensitivity);
    ESP_LOGI(TAG, "Config Hide BPM flasher: %d", (int)ControlData.ConfigData.GeneralConfig.GeneralHideBPM);
    ESP_LOGI(TAG, "Config LCD Pixel Clock: %d", (int)ControlData.ConfigData.LCDPanelConfig.PixelClock);
    ESP_LOGI(TAG, "Config LCD Porch: %d", (int)ControlData.ConfigData.LCDPanelConfig.Porch);

    for (uint8_t loop = 0; loop < MAX_EXTERNAL_EFFECT_FOOTSWITCHES; loop++)
    {
        ESP_LOGI(TAG, "Config Ext Footsw Effect %d Switch: %d", (int)loop, (int)ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[loop].Switch);
        ESP_LOGI(TAG, "Config Ext Footsw Effect %d CC: %d", (int)loop, (int)ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[loop].CC);
        ESP_LOGI(TAG, "Config Ext Footsw Effect %d Val 1: %d", (int)loop, (int)ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[loop].Value_1);
        ESP_LOGI(TAG, "Config Ext Footsw Effect %d Val 2: %d", (int)loop, (int)ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[loop].Value_2);
    }
    
    for (uint8_t loop = 0; loop < MAX_INTERNAL_EFFECT_FOOTSWITCHES; loop++)
    {
        ESP_LOGI(TAG, "Config Int Footsw Effect %d Switch: %d", (int)loop, (int)ControlData.ConfigData.FootSwitchConfig.InternalFootswitchEffectConfig[loop].Switch);
        ESP_LOGI(TAG, "Config Int Footsw Effect %d CC: %d", (int)loop, (int)ControlData.ConfigData.FootSwitchConfig.InternalFootswitchEffectConfig[loop].CC);
        ESP_LOGI(TAG, "Config Int Footsw Effect %d Val 1: %d", (int)loop, (int)ControlData.ConfigData.FootSwitchConfig.InternalFootswitchEffectConfig[loop].Value_1);
        ESP_LOGI(TAG, "Config Int Footsw Effect %d Val 2: %d", (int)loop, (int)ControlData.ConfigData.FootSwitchConfig.InternalFootswitchEffectConfig[loop].Value_2);
    }
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      none
* NOTES:       none
****************************************************************************/
static uint8_t SavePresetUserText(uint16_t preset_index, char* text)
{
    esp_err_t err;
    nvs_handle_t my_handle;
    uint8_t result = 0;
    char key[10];
    
    // build key from preset index
    sprintf(key, "ut%d", (int)preset_index);

    utf8_text_cut(text, MAX_PRESET_USER_TEXT_LENGTH);

    ESP_LOGI(TAG, "Writing SavePresetUserText for preset: %d", (int)preset_index);

    // open storage
    err = nvs_open("storage", NVS_READWRITE, &my_handle);

    if (err == ESP_OK) 
    {
        // write 
        err = nvs_set_str(my_handle, key, text);

        switch (err) 
        {
            case ESP_OK:
            {
                result = 1;

                ESP_LOGI(TAG, "Wrote SavePresetUserText OK");
            } break;
            
            default:
            {
                ESP_LOGE(TAG, "Error (%s) writing SavePresetUserText\n", esp_err_to_name(err));
            } break;
        }

        // commit value
        if (nvs_commit(my_handle) != ESP_OK)
        {
            result = 0;
        }

        // close
        nvs_close(my_handle);
    }
    else
    {
        ESP_LOGE(TAG, "Write SavePresetUserText failed to open");
    }

    return result;
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      none
* NOTES:       none
****************************************************************************/
static uint8_t __attribute__((unused)) LoadPresetUserText(uint16_t preset_index, char* text)
{
    esp_err_t err;
    nvs_handle_t my_handle;
    uint8_t result = 0;
    char key[10];
    size_t required_size;
    
    // build key from preset index
    sprintf(key, "ut%d", (int)preset_index);

    // default to empty string
    text[0] = 0;

    ESP_LOGI(TAG, "Reading LoadPresetUserText for preset: %d", (int)preset_index);

    // open storage
    err = nvs_open("storage", NVS_READWRITE, &my_handle);

    if (err == ESP_OK) 
    {
        // read
        required_size = MAX_PRESET_USER_TEXT_LENGTH;
        err = nvs_get_str(my_handle, key, text, &required_size);

        // clamp text at max length and ensure its null terminated
        text[MAX_PRESET_USER_TEXT_LENGTH - 1] = 0;

        switch (err) 
        {
            case ESP_OK:
            {
                result = 1;

                ESP_LOGI(TAG, "Read LoadPresetUserText OK");
            } break;
            
            case ESP_ERR_NVS_NOT_FOUND:
            {
                ESP_LOGI(TAG, "Read LoadPresetUserText not set");
            } break;

            default:
            {
                ESP_LOGE(TAG, "Error (%s) reading LoadPresetUserText\n", esp_err_to_name(err));
            } break;
        }

        // close
        nvs_close(my_handle);
    }
    else
    {
        ESP_LOGE(TAG, "Read LoadPresetUserText failed to open");
    }

    return result;
}
/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      
* NOTES:       
*****************************************************************************/
static void SetDefaultBluetoothConfig(void)
{
    ControlData.ConfigData.BTConfig.BTMode = BT_MODE_CENTRAL;
    ControlData.ConfigData.BTConfig.BTClientMvaveChocolateEnable = 1;
    ControlData.ConfigData.BTConfig.BTClientXviveMD1Enable = 1;
    ControlData.ConfigData.BTConfig.BTClientCustomEnable = 0;
    memset((void*)ControlData.ConfigData.BTConfig.BTClientCustomName, 0, sizeof(ControlData.ConfigData.BTConfig.BTClientCustomName));
    strcpy(ControlData.ConfigData.BTConfig.BTPeripheralName, "TnxBT");
}

static void SetDefaultMidiConfig(void)
{
#if CONFIG_TONEX_CONTROLLER_DEFAULT_MIDI_ENABLE
    ControlData.ConfigData.MidiConfig.MidiSerialEnable = 1;
#else
    ControlData.ConfigData.MidiConfig.MidiSerialEnable = 0;
#endif

    ControlData.ConfigData.MidiConfig.MidiChannel = 1;
    ControlData.ConfigData.MidiConfig.EnableBTmidiCC = 0;
    ControlData.ConfigData.MidiConfig.MidiFeedbackEnable = 0;
}

static void SetDefaultFootswitchConfig(void)
{
    ControlData.ConfigData.FootSwitchConfig.FootswitchMode = FOOTSWITCH_LAYOUT_1X2;
    ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchPresetLayout = FOOTSWITCH_LAYOUT_1X4;
    memset((void*)ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig, 0, sizeof(ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig));
    memset((void*)ControlData.ConfigData.FootSwitchConfig.InternalFootswitchEffectConfig, 0, sizeof(ControlData.ConfigData.FootSwitchConfig.InternalFootswitchEffectConfig));

    // default to no switches configured
    for (uint8_t loop = 0; loop < MAX_EXTERNAL_EFFECT_FOOTSWITCHES; loop++)
    {
        ControlData.ConfigData.FootSwitchConfig.ExternalFootswitchEffectConfig[loop].Switch = SWITCH_NOT_USED;
    }

    for (uint8_t loop = 0; loop < MAX_INTERNAL_EFFECT_FOOTSWITCHES; loop++)
    {
        ControlData.ConfigData.FootSwitchConfig.InternalFootswitchEffectConfig[loop].Switch = SWITCH_NOT_USED;
    }

    ControlData.ConfigData.SX1509Address = SX1509_ADDRESS_DEFAULT;
}

static void SetDefaultWiFiConfig(void)
{
    ControlData.ConfigData.WiFiConfig.WiFiMode = WIFI_MODE_ACCESS_POINT_TIMED;
    strcpy(ControlData.ConfigData.WiFiConfig.WifiSSID, "TonexConfig");
    strcpy(ControlData.ConfigData.WiFiConfig.WifiPassword, "12345678");
    strcpy(ControlData.ConfigData.WiFiConfig.MDNSName, "tonex");
    ControlData.ConfigData.WiFiConfig.WifiTxPower = WIFI_TX_POWER_25;
}

static void SetDefaultPresetMapConfig(void)
{
    // default to 1:1 mappings
    for (uint8_t loop = 0; loop < MAX_SUPPORTED_PRESETS; loop++)
    {
        ControlData.ConfigData.PresetOrderMappingConfig.PresetOrder[loop] = loop;
    }

    for (uint8_t loop = 0; loop < MAX_PC_MAP; loop++)
    {
        // issue here, really need to use (loop + usb_get_first_preset_index_for_connected_modeller()) but modeller may not yet be connected
        ControlData.ConfigData.PCMapConfig.PCMap[loop] = loop;
    }
}

static void SetDefaultGeneralConfig(void)
{
    ControlData.ConfigData.GeneralConfig.GeneralDoublePressToggleBypass = 0;
    ControlData.ConfigData.GeneralConfig.GeneralLoopAround = 0;

    ControlData.ConfigData.GeneralConfig.GeneralScreenRotation = SCREEN_ROTATION_0;

    ControlData.ConfigData.GeneralConfig.GeneralSavePresetToSlot = SAVE_PRESET_SLOT_C;
    ControlData.ConfigData.GeneralConfig.GeneralEnableTouchHigherSensitivity = 0;
    ControlData.ConfigData.GeneralConfig.GeneralHideBPM = 0;
    ControlData.ConfigData.GeneralConfig.GeneralToneSync = TONE_SYNC_ASK;
    ControlData.ConfigData.LCDPanelConfig.PixelClock = LCD_PANEL_CONFIG_PIXEL_CLOCK_DEFAULT;
    ControlData.ConfigData.LCDPanelConfig.Porch = LCD_PANEL_CONFIG_PORCH_DEFAULT;
}

void control_set_default_config(void)
{
    SetDefaultBluetoothConfig();
    SetDefaultMidiConfig();
    SetDefaultFootswitchConfig();
    SetDefaultWiFiConfig();
    SetDefaultPresetMapConfig();
    SetDefaultGeneralConfig();
}

// Erases all stored settings, including skins and per-preset text. Defaults are rebuilt on next boot
static esp_err_t EraseAllUserData(void)
{
    nvs_handle_t my_handle;
    esp_err_t err = nvs_open("storage", NVS_READWRITE, &my_handle);

    if (err != ESP_OK)
    {
        return err;
    }

    err = nvs_erase_all(my_handle);
    if (err == ESP_OK)
    {
        err = nvs_commit(my_handle);
    }

    nvs_close(my_handle);
    return err;
}

static esp_err_t ErasePresetUserTexts(void)
{
    nvs_handle_t my_handle;
    char key[10];
    esp_err_t err = nvs_open("storage", NVS_READWRITE, &my_handle);

    if (err != ESP_OK)
    {
        return err;
    }

    for (int preset = 0; (preset < MAX_SUPPORTED_PRESETS) && (err == ESP_OK); preset++)
    {
        snprintf(key, sizeof(key), "ut%d", preset);
        err = nvs_erase_key(my_handle, key);

        if (err == ESP_ERR_NVS_NOT_FOUND)
        {
            // this preset has no text saved
            err = ESP_OK;
        }
    }

    if (err == ESP_OK)
    {
        err = nvs_commit(my_handle);
    }

    nvs_close(my_handle);
    return err;
}

static esp_err_t ResetConfig(uint32_t groups)
{
    if (groups & CONFIG_RESET_BLUETOOTH)
    {
        // has no effect while Bluetooth is disabled
        midi_delete_bluetooth_bonds();
    }

    if (groups == CONFIG_RESET_ALL)
    {
        // it is stored somewhere else, and must not keep the rest from being erased
        esp_err_t setlist_err = setlist_clear();
        esp_err_t err = EraseAllUserData();
        return (err == ESP_OK) ? setlist_err : err;
    }

    if (groups & CONFIG_RESET_APPEARANCE)
    {
        esp_err_t err = ErasePresetUserTexts();
        if (err == ESP_OK)
        {
            err = preset_favorites_clear();
        }
        if (err == ESP_OK)
        {
            err = setlist_clear();
        }
        if (err == ESP_OK)
        {
            err = skin_choice_clear();
        }
        if (err != ESP_OK)
        {
            return err;
        }

        memset((void*)&ControlData.ConfigData.SkinConfig, 0, sizeof(ControlData.ConfigData.SkinConfig));
    }

    if (groups & CONFIG_RESET_BLUETOOTH)
    {
        SetDefaultBluetoothConfig();
    }

    if (groups & CONFIG_RESET_MIDI)
    {
        SetDefaultMidiConfig();
    }

    if (groups & CONFIG_RESET_FOOTSWITCH)
    {
        SetDefaultFootswitchConfig();
    }

    if (groups & CONFIG_RESET_WIFI)
    {
        SetDefaultWiFiConfig();
    }

    if (groups & CONFIG_RESET_PRESET_MAP)
    {
        SetDefaultPresetMapConfig();
    }

    if (groups & CONFIG_RESET_GENERAL)
    {
        SetDefaultGeneralConfig();
    }

    return SaveUserData();
}

void control_request_config_reset(uint32_t groups)
{
    tControlMessage message;

    if ((groups == 0) || ((groups & ~CONFIG_RESET_ALL) != 0))
    {
        ESP_LOGW(TAG, "Ignoring invalid config reset groups 0x%X", (unsigned int)groups);
        return;
    }

    message.Event = EVENT_RESET_CONFIG;
    message.Value = groups;

    // send to queue
    if (xQueueSend(control_input_queue, (void*)&message, pdMS_TO_TICKS(CONTROL_QUEUE_WRITE_TIMEOUT)) != pdPASS)
    {
        ESP_LOGE(TAG, "control_request_config_reset queue send failed!");
    }
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      
* NOTES:       
*****************************************************************************/
esp_err_t control_get_connected_modeller_params_locked_access(tModellerParameter** param_ptr)
{
    return tonex_params_get_locked_access(param_ptr);
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      
* NOTES:       
*****************************************************************************/
esp_err_t control_release_connected_modeller_params_locked_access(void)
{
    return tonex_params_release_locked_access();
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      
* NOTES:       
*****************************************************************************/
void control_task(void *arg)
{
    tControlMessage message;

    ESP_LOGI(TAG, "Control task start");

    while (1) 
    {
        // check for any input messages
        if (xQueueReceive(control_input_queue, (void*)&message, pdMS_TO_TICKS(20)) == pdPASS)
        {
            // process it
            process_control_command(&message);
        }
        else
        {
            // they are newer than those in the queue
            handle_kept_requests();
        }

        // don't hog the CPU
        vTaskDelay(pdMS_TO_TICKS(3));
	}
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      
* NOTES:       
*****************************************************************************/
void control_load_config(void)
{
    esp_err_t ret;

    memset((void*)&ControlData, 0, sizeof(ControlData));
 
    // default config, will be overwritten or used as default
    control_set_default_config();
   
    // Initialize NVS
    ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) 
    {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    if (ret != ESP_OK)
    {
        ESP_LOGE(TAG, "Failed to init NVS");
    }

    // check if we need to migrate user data from old scheme to new scheme
    MigrateUserData();

    // load the non-volatile user data
    LoadUserData();
}

/****************************************************************************
* NAME:        
* DESCRIPTION: 
* PARAMETERS:  
* RETURN:      
* NOTES:       
*****************************************************************************/
void control_init(void)
{
    // create queue for commands from other threads
    control_input_queue = xQueueCreate(20, sizeof(tControlMessage));
    if (control_input_queue == NULL)
    {
        ESP_LOGE(TAG, "Failed to create control input queue!");
    }
    if (!kept_messages_init(&kept_requests, sizeof(tControlMessage), MAX_KEPT_REQUESTS, is_same_request))
    {
        ESP_LOGE(TAG, "No memory for kept requests");
    }

    xTaskCreatePinnedToCore(control_task, "CTRL", CTRL_TASK_STACK_SIZE, NULL, CTRL_TASK_PRIORITY, NULL, 1);
}
