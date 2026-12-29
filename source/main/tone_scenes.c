#include <math.h>
#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "esp_err.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "control.h"
#include "tonex_params.h"
#include "tone_memory.h"
#include "tone_scenes.h"

#define PARTITION           "scenes"
#define NVS_NAMESPACE       "scenes"
#define SCENE_PRESETS       20              // of the Tonex One
#define FORMAT_VERSION      1
#define EQUAL_TOLERANCE     0.001f
#define KEY_LENGTH          8

typedef struct
{
    uint16_t version;
    uint16_t saved;                         // one bit for each scene
    float values[TONE_SCENE_COUNT][TONEX_PARAM_LAST];
} tPresetScenes;

static const char* TAG = "app_scenes";

static tPresetScenes* Scenes = NULL;        // protected by the lock of the parameters
static uint8_t LastUsed[SCENE_PRESETS];     // scene + 1, 0 for none

static bool is_valid(uint16_t preset, uint8_t scene)
{
    return (Scenes != NULL) && (preset < SCENE_PRESETS) && (scene < TONE_SCENE_COUNT);
}

static void make_key(uint16_t preset, char* key)
{
    snprintf(key, KEY_LENGTH, "p%u", (unsigned)(preset % SCENE_PRESETS));
}

static esp_err_t init_partition(void)
{
    esp_err_t err = nvs_flash_init_partition(PARTITION);

    if ((err == ESP_ERR_NVS_NO_FREE_PAGES) || (err == ESP_ERR_NVS_NEW_VERSION_FOUND))
    {
        ESP_LOGW(TAG, "Partition is unreadable, erasing it");
        err = nvs_flash_erase_partition(PARTITION);
        if (err == ESP_OK)
        {
            err = nvs_flash_init_partition(PARTITION);
        }
    }
    return err;
}

void tone_scenes_load(void)
{
    nvs_handle_t handle;
    size_t size = SCENE_PRESETS * sizeof(tPresetScenes);

    heap_caps_free(Scenes);
    Scenes = heap_caps_malloc(size, MALLOC_CAP_SPIRAM);
    if (Scenes == NULL)
    {
        ESP_LOGE(TAG, "No memory");
        return;
    }
    memset((void*)Scenes, 0, size);

    esp_err_t err = init_partition();
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "No storage for scenes: %s", esp_err_to_name(err));
        return;
    }
    if (nvs_open_from_partition(PARTITION, NVS_NAMESPACE, NVS_READONLY, &handle) != ESP_OK)
    {
        // nothing was saved yet
        return;
    }

    for (uint16_t preset = 0; preset < SCENE_PRESETS; preset++)
    {
        char key[KEY_LENGTH];
        size_t length = sizeof(tPresetScenes);

        make_key(preset, key);
        err = nvs_get_blob(handle, key, (void*)&Scenes[preset], &length);
        if ((err != ESP_OK) || (length != sizeof(tPresetScenes)) || (Scenes[preset].version != FORMAT_VERSION))
        {
            if (err != ESP_ERR_NVS_NOT_FOUND)
            {
                ESP_LOGE(TAG, "Scenes of preset %d can't be used", (int)preset);
            }
            memset((void*)&Scenes[preset], 0, sizeof(tPresetScenes));
        }
    }
    nvs_close(handle);
}

bool tone_scenes_is_saved(uint16_t preset, uint8_t scene)
{
    return is_valid(preset, scene) && ((Scenes[preset].saved & (1 << scene)) != 0);
}

bool tone_scenes_is_active(uint16_t preset, uint8_t scene)
{
    tModellerParameter* params;
    bool is_equal = true;

    if (!tone_scenes_is_saved(preset, scene) || (tonex_params_get_locked_access(&params) != ESP_OK))
    {
        return false;
    }
    for (uint16_t index = 0; is_equal && (index < TONEX_PARAM_LAST); index++)
    {
        is_equal = fabsf(params[index].Value - Scenes[preset].values[scene][index]) < EQUAL_TOLERANCE;
    }
    tonex_params_release_locked_access();
    return is_equal;
}

int tone_scenes_get_current(uint16_t preset, bool* is_changed)
{
    int last = is_valid(preset, 0) ? (int)LastUsed[preset] - 1 : -1;

    *is_changed = false;
    if ((last >= 0) && tone_scenes_is_active(preset, (uint8_t)last))
    {
        return last;
    }
    for (uint8_t scene = 0; scene < TONE_SCENE_COUNT; scene++)
    {
        if (tone_scenes_is_active(preset, scene))
        {
            return scene;
        }
    }
    *is_changed = last >= 0;
    return last;
}

void tone_scenes_use(uint16_t preset, uint8_t scene)
{
    if (tone_scenes_is_saved(preset, scene))
    {
        LastUsed[preset] = scene + 1;
    }
}

void tone_scenes_forget_use(uint16_t preset)
{
    if (is_valid(preset, 0))
    {
        LastUsed[preset] = 0;
    }
}

bool tone_scenes_capture(uint16_t preset, uint8_t scene)
{
    tModellerParameter* params;

    if (!is_valid(preset, scene) || (tonex_params_get_locked_access(&params) != ESP_OK))
    {
        return false;
    }
    for (uint16_t index = 0; index < TONEX_PARAM_LAST; index++)
    {
        Scenes[preset].values[scene][index] = params[index].Value;
    }
    Scenes[preset].version = FORMAT_VERSION;
    Scenes[preset].saved |= 1 << scene;
    LastUsed[preset] = scene + 1;
    tonex_params_release_locked_access();
    return true;
}

bool tone_scenes_get(uint16_t preset, uint8_t scene, float* values)
{
    tModellerParameter* params;

    if (!tone_scenes_is_saved(preset, scene) || (tonex_params_get_locked_access(&params) != ESP_OK))
    {
        return false;
    }
    memcpy((void*)values, (void*)Scenes[preset].values[scene], sizeof(Scenes[preset].values[scene]));
    tonex_params_release_locked_access();
    return true;
}

bool tone_scenes_has_any(uint16_t preset)
{
    return is_valid(preset, 0) && (Scenes[preset].saved != 0);
}

void tone_scenes_clear(uint16_t preset)
{
    tModellerParameter* params;

    if (is_valid(preset, 0) && (tonex_params_get_locked_access(&params) == ESP_OK))
    {
        Scenes[preset].saved = 0;
        LastUsed[preset] = 0;
        tonex_params_release_locked_access();
    }
}

static bool merge_scene(const tModellerParameter* params, const float* old_values, const float* new_values, float* values)
{
    bool has_changed = false;

    for (uint16_t index = 0; index < TONEX_PARAM_LAST; index++)
    {
        bool is_own_value = tone_memory_is_different(&params[index], values[index], old_values[index]);

        if (!is_own_value && tone_memory_is_different(&params[index], new_values[index], old_values[index]))
        {
            values[index] = new_values[index];
            has_changed = true;
        }
    }
    return has_changed;
}

bool tone_scenes_merge(uint16_t preset, const float* old_values, const float* new_values)
{
    tModellerParameter* params;
    bool has_changed = false;

    if (!is_valid(preset, 0) || (tonex_params_get_locked_access(&params) != ESP_OK))
    {
        return false;
    }
    for (uint8_t scene = 0; scene < TONE_SCENE_COUNT; scene++)
    {
        if (tone_scenes_is_saved(preset, scene))
        {
            has_changed |= merge_scene(params, old_values, new_values, Scenes[preset].values[scene]);
        }
    }
    tonex_params_release_locked_access();
    return has_changed;
}

esp_err_t tone_scenes_save(uint16_t preset)
{
    nvs_handle_t handle;
    char key[KEY_LENGTH];

    if (!is_valid(preset, 0))
    {
        return ESP_FAIL;
    }

    make_key(preset, key);
    esp_err_t err = nvs_open_from_partition(PARTITION, NVS_NAMESPACE, NVS_READWRITE, &handle);
    if (err == ESP_OK)
    {
        err = nvs_set_blob(handle, key, (void*)&Scenes[preset], sizeof(tPresetScenes));
        if (err == ESP_OK)
        {
            err = nvs_commit(handle);
        }
        nvs_close(handle);
    }
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "Save failed: %s", esp_err_to_name(err));
    }
    return err;
}
