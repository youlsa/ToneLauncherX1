#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "control.h"
#include "tonex_params.h"
#include "tone_backup.h"

#define PARTITION           "scenes"
#define NVS_NAMESPACE       "tonebackup"
#define FORMAT_VERSION      2
#define KEY_LENGTH          8
#define REPLY_TIMEOUT_MS    3000
#define SETTLE_TIME_MS      1000
#define FLOAT_MARKER        0x88

typedef struct
{
    uint32_t version;
    char name[MAX_PRESET_NAME_LENGTH];
    float values[TONEX_PARAM_LAST];
} tPresetTone;

typedef enum
{
    READER_IDLE,
    READER_READING,
    READER_FAILED
} tReaderState;

static const char* TAG = "app_backup";

static tPresetTone* Saved = NULL;           // protected by the lock of the parameters
static tPresetTone* Incoming = NULL;
static char Names[TONE_BACKUP_PRESETS][MAX_PRESET_NAME_LENGTH];
static tReaderState reader = READER_IDLE;
static uint16_t wanted;
static uint32_t last_time;

static void make_key(uint16_t preset, char* key)
{
    snprintf(key, KEY_LENGTH, "p%u", (unsigned)(preset % TONE_BACKUP_PRESETS));
}

void tone_backup_load(void)
{
    const size_t size = TONE_BACKUP_PRESETS * sizeof(tPresetTone);
    nvs_handle_t handle;

    heap_caps_free(Saved);
    heap_caps_free(Incoming);
    Saved = heap_caps_calloc(1, size, MALLOC_CAP_SPIRAM);
    Incoming = heap_caps_calloc(1, size, MALLOC_CAP_SPIRAM);
    if ((Saved == NULL) || (Incoming == NULL))
    {
        ESP_LOGE(TAG, "No memory");
        return;
    }
    if (nvs_open_from_partition(PARTITION, NVS_NAMESPACE, NVS_READONLY, &handle) != ESP_OK)
    {
        // nothing was saved yet
        return;
    }
    for (uint16_t preset = 0; preset < TONE_BACKUP_PRESETS; preset++)
    {
        char key[KEY_LENGTH];
        size_t length = sizeof(tPresetTone);

        make_key(preset, key);
        if ((nvs_get_blob(handle, key, (void*)&Saved[preset], &length) != ESP_OK) || (length != sizeof(tPresetTone)))
        {
            Saved[preset].version = 0;
        }
    }
    nvs_close(handle);
}

bool tone_backup_get(uint16_t preset, float* values)
{
    tModellerParameter* params;

    if ((Saved == NULL) || (preset >= TONE_BACKUP_PRESETS) || (tonex_params_get_locked_access(&params) != ESP_OK))
    {
        return false;
    }
    bool is_valid = Saved[preset].version == FORMAT_VERSION;
    if (is_valid)
    {
        memcpy((void*)values, (void*)Saved[preset].values, sizeof(Saved[preset].values));
    }
    tonex_params_release_locked_access();
    return is_valid;
}

bool tone_backup_get_name(uint16_t preset, char* name)
{
    tModellerParameter* params;

    if (!tone_backup_is_saved() || (preset >= TONE_BACKUP_PRESETS) || (tonex_params_get_locked_access(&params) != ESP_OK))
    {
        return false;
    }
    snprintf(name, MAX_PRESET_NAME_LENGTH, "%s", Saved[preset].name);
    tonex_params_release_locked_access();
    return true;
}

const char* tone_backup_get_synced_name(uint16_t preset)
{
    return (preset < TONE_BACKUP_PRESETS) ? Names[preset] : "";
}

bool tone_backup_is_saved(void)
{
    return (Saved != NULL) && (Saved[0].version == FORMAT_VERSION);
}

esp_err_t tone_backup_save(void)
{
    nvs_handle_t handle;

    if (!tone_backup_is_saved())
    {
        return ESP_FAIL;
    }

    esp_err_t err = nvs_open_from_partition(PARTITION, NVS_NAMESPACE, NVS_READWRITE, &handle);
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "No storage: %s", esp_err_to_name(err));
        return err;
    }
    for (uint16_t preset = 0; (err == ESP_OK) && (preset < TONE_BACKUP_PRESETS); preset++)
    {
        char key[KEY_LENGTH];

        make_key(preset, key);
        err = nvs_set_blob(handle, key, (void*)&Saved[preset], sizeof(tPresetTone));
    }
    if (err == ESP_OK)
    {
        err = nvs_commit(handle);
    }
    nvs_close(handle);
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "Save failed: %s", esp_err_to_name(err));
    }
    return err;
}

void tone_backup_note_name(uint16_t preset, const char* name)
{
    if (preset < TONE_BACKUP_PRESETS)
    {
        snprintf(Names[preset], sizeof(Names[preset]), "%s", name);
    }
}

void tone_backup_start(uint32_t time_ms)
{
    reader = READER_READING;
    wanted = 0;
    last_time = time_ms;
}

bool tone_backup_is_reading(void) { return reader != READER_IDLE; }
uint16_t tone_backup_get_wanted(void) { return wanted; }
void tone_backup_stop(void) { reader = READER_IDLE; }

void tone_backup_fail(uint32_t time_ms)
{
    if (reader == READER_READING)
    {
        ESP_LOGW(TAG, "Stopped at preset %d", (int)wanted);
        reader = READER_FAILED;
    }
    last_time = time_ms;
}

bool tone_backup_check_failed(uint32_t time_ms)
{
    if ((reader == READER_READING) && (time_ms - last_time > REPLY_TIMEOUT_MS))
    {
        tone_backup_fail(time_ms);
    }
    if ((reader == READER_FAILED) && (time_ms - last_time > SETTLE_TIME_MS))
    {
        reader = READER_IDLE;
        return true;
    }
    return false;
}

// a marker and a float for each parameter
bool tone_backup_parse(const uint8_t* data, uint16_t length, float* values)
{
    static const uint8_t Start[] = {0xBA, 0x03, 0xBA, 0x6D};
    const uint16_t item = 1 + sizeof(float);
    const uint32_t needed = sizeof(Start) + TONEX_PARAM_LAST * item;

    for (uint32_t offset = 0; offset + needed <= length; offset++)
    {
        if (memcmp(&data[offset], Start, sizeof(Start)) != 0)
        {
            continue;
        }

        const uint8_t* next = &data[offset + sizeof(Start)];
        for (uint16_t index = 0; index < TONEX_PARAM_LAST; index++, next += item)
        {
            if (*next != FLOAT_MARKER)
            {
                return false;
            }
            memcpy((void*)&values[index], &next[1], sizeof(float));
        }
        return true;
    }
    return false;
}

static bool keep_all(void)
{
    tModellerParameter* params;

    if (tonex_params_get_locked_access(&params) != ESP_OK)
    {
        return false;
    }
    memcpy((void*)Saved, (void*)Incoming, TONE_BACKUP_PRESETS * sizeof(tPresetTone));
    tonex_params_release_locked_access();
    return true;
}

tToneBackupStep tone_backup_receive(const char* name, const uint8_t* data, uint16_t length, uint32_t time_ms)
{
    if ((reader != READER_READING) || (Saved == NULL) || (Incoming == NULL) || (strcmp(name, Names[wanted]) != 0)
        || !tone_backup_parse(data, length, Incoming[wanted].values))
    {
        tone_backup_fail(time_ms);
        return TONE_BACKUP_WAIT;
    }

    Incoming[wanted].version = FORMAT_VERSION;
    snprintf(Incoming[wanted].name, sizeof(Incoming[wanted].name), "%s", name);
    last_time = time_ms;
    if (wanted + 1 < TONE_BACKUP_PRESETS)
    {
        wanted++;
        return TONE_BACKUP_NEXT;
    }
    if (!keep_all())
    {
        tone_backup_fail(time_ms);
        return TONE_BACKUP_WAIT;
    }
    reader = READER_IDLE;
    return TONE_BACKUP_COMPLETE;
}
