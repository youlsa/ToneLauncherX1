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
#include "tone_origin.h"

#define PARTITION           "scenes"
#define NVS_NAMESPACE       "origtones"
#define FORMAT_VERSION      1
#define PRESETS             TONE_BACKUP_PRESETS
#define KEY_LENGTH          8

typedef struct
{
    uint32_t version;
    char name[MAX_PRESET_NAME_LENGTH];
    float values[TONEX_PARAM_LAST];
} tOrigin;

typedef struct
{
    uint16_t first;
    uint16_t end;
} tRange;

static const char* TAG = "app_tone_origin";

static const tRange Ranges[TONE_EFFECT_ALL + 1] =
{
    [TONE_EFFECT_GATE] = {TONEX_PARAM_NOISE_GATE_POST, TONEX_PARAM_COMP_POST},
    [TONE_EFFECT_COMP] = {TONEX_PARAM_COMP_POST, TONEX_PARAM_EQ_POST},
    [TONE_EFFECT_AMP] = {TONEX_PARAM_MODEL_AMP_ENABLE, TONEX_PARAM_REVERB_POSITION},
    [TONE_EFFECT_EQ] = {TONEX_PARAM_EQ_POST, TONEX_PARAM_MODEL_AMP_ENABLE},
    [TONE_EFFECT_MOD] = {TONEX_PARAM_MODULATION_POST, TONEX_PARAM_DELAY_POST},
    [TONE_EFFECT_DELAY] = {TONEX_PARAM_DELAY_POST, TONEX_PARAM_LAST},
    [TONE_EFFECT_REVERB] = {TONEX_PARAM_REVERB_POSITION, TONEX_PARAM_MODULATION_POST},
    [TONE_EFFECT_ALL] = {0, TONEX_PARAM_LAST},
};

static tOrigin* Saved = NULL;               // protected by the lock of the parameters
static tOrigin* Incoming = NULL;
static bool is_unsaved[PRESETS];            // too
static bool is_new[PRESETS];
static bool is_reading = false;
static uint16_t start_preset;

static void make_key(uint16_t preset, char* key)
{
    snprintf(key, KEY_LENGTH, "p%u", (unsigned)(preset % PRESETS));
}

void tone_origin_load(void)
{
    nvs_handle_t handle;

    heap_caps_free(Saved);
    heap_caps_free(Incoming);
    Saved = heap_caps_calloc(PRESETS, sizeof(tOrigin), MALLOC_CAP_SPIRAM);
    Incoming = heap_caps_calloc(PRESETS, sizeof(tOrigin), MALLOC_CAP_SPIRAM);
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
    for (uint16_t preset = 0; preset < PRESETS; preset++)
    {
        char key[KEY_LENGTH];
        size_t length = sizeof(tOrigin);

        make_key(preset, key);
        if ((nvs_get_blob(handle, key, (void*)&Saved[preset], &length) != ESP_OK) || (length != sizeof(tOrigin))
            || (Saved[preset].version != FORMAT_VERSION))
        {
            memset((void*)&Saved[preset], 0, sizeof(tOrigin));
        }
        Saved[preset].name[MAX_PRESET_NAME_LENGTH - 1] = 0;
    }
    nvs_close(handle);
}

static bool is_known(uint16_t preset, const char* name)
{
    return (Saved[preset].version == FORMAT_VERSION) && (strcmp(Saved[preset].name, name) == 0);
}

bool tone_origin_get(uint16_t preset, const char* name, float* values)
{
    tModellerParameter* params;

    if ((Saved == NULL) || (preset >= PRESETS) || (tonex_params_get_locked_access(&params) != ESP_OK))
    {
        return false;
    }
    bool is_valid = is_known(preset, name);
    if (is_valid)
    {
        memcpy((void*)values, (void*)Saved[preset].values, sizeof(Saved[preset].values));
    }
    tonex_params_release_locked_access();
    return is_valid;
}

bool tone_origin_get_range(tToneEffect effect, uint16_t* first, uint16_t* end)
{
    if ((uint32_t)effect > TONE_EFFECT_ALL)
    {
        return false;
    }
    *first = Ranges[effect].first;
    *end = Ranges[effect].end;
    return true;
}

void tone_origin_start(uint16_t active_preset)
{
    memset((void*)is_new, 0, sizeof(is_new));
    start_preset = active_preset;
    is_reading = (Saved != NULL) && (Incoming != NULL);
}

void tone_origin_check_active(uint16_t active_preset)
{
    if (is_reading && (active_preset != start_preset))
    {
        ESP_LOGW(TAG, "Preset changed, not kept");
        is_reading = false;
    }
}

void tone_origin_receive(uint16_t preset, const char* name, const uint8_t* data, uint16_t length)
{
    if (!is_reading || (preset >= PRESETS) || (name[0] == 0) || is_known(preset, name))
    {
        return;
    }
    if (!tone_backup_parse(data, length, Incoming[preset].values))
    {
        ESP_LOGW(TAG, "No values of preset %d", (int)preset);
        return;
    }
    Incoming[preset].version = FORMAT_VERSION;
    snprintf(Incoming[preset].name, sizeof(Incoming[preset].name), "%s", name);
    is_new[preset] = true;
}

bool tone_origin_finish(void)
{
    tModellerParameter* params;
    bool has_new = false;

    if (!is_reading || (tonex_params_get_locked_access(&params) != ESP_OK))
    {
        return false;
    }
    is_reading = false;
    for (uint16_t preset = 0; preset < PRESETS; preset++)
    {
        if (is_new[preset])
        {
            Saved[preset] = Incoming[preset];
            is_unsaved[preset] = true;
            has_new = true;
        }
    }
    tonex_params_release_locked_access();
    return has_new;
}

bool tone_origin_keep_current(uint16_t preset, const char* name)
{
    tModellerParameter* params;

    if ((Saved == NULL) || (preset >= PRESETS) || (name[0] == 0) || (tonex_params_get_locked_access(&params) != ESP_OK))
    {
        return false;
    }
    Saved[preset].version = FORMAT_VERSION;
    snprintf(Saved[preset].name, sizeof(Saved[preset].name), "%s", name);
    for (uint16_t index = 0; index < TONEX_PARAM_LAST; index++)
    {
        Saved[preset].values[index] = params[index].Value;
    }
    is_unsaved[preset] = true;
    tonex_params_release_locked_access();
    return true;
}

static bool take_unsaved(uint16_t preset, tOrigin* origin)
{
    tModellerParameter* params;

    if (tonex_params_get_locked_access(&params) != ESP_OK)
    {
        return false;
    }
    bool is_taken = is_unsaved[preset];
    if (is_taken)
    {
        *origin = Saved[preset];
        is_unsaved[preset] = false;
    }
    tonex_params_release_locked_access();
    return is_taken;
}

static void keep_unsaved(uint16_t preset)
{
    tModellerParameter* params;

    if (tonex_params_get_locked_access(&params) == ESP_OK)
    {
        is_unsaved[preset] = true;
        tonex_params_release_locked_access();
    }
}

esp_err_t tone_origin_save(void)
{
    static tOrigin origin;
    nvs_handle_t handle;

    if (Saved == NULL)
    {
        return ESP_FAIL;
    }

    esp_err_t err = nvs_open_from_partition(PARTITION, NVS_NAMESPACE, NVS_READWRITE, &handle);
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "No storage: %s", esp_err_to_name(err));
        return err;
    }
    for (uint16_t preset = 0; (err == ESP_OK) && (preset < PRESETS); preset++)
    {
        char key[KEY_LENGTH];

        if (take_unsaved(preset, &origin))
        {
            make_key(preset, key);
            err = nvs_set_blob(handle, key, (void*)&origin, sizeof(origin));
            if (err != ESP_OK)
            {
                // the next save tries it again
                keep_unsaved(preset);
            }
        }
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
