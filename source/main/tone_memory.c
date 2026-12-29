#include <math.h>
#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "control.h"
#include "tonex_params.h"
#include "tone_memory.h"

#define PARTITION           "scenes"
#define NVS_NAMESPACE       "lasttones"
#define FORMAT_VERSION      1
#define PRESETS             20              // of the Tonex One
#define KEY_LENGTH          8
#define QUIET_TIME_MS       2000            // so that turning a knob is one write to the flash. The power can go at any time
#define DESCRIBED           3
#define CHECK_PERIOD_MS     200
#define SMALLEST_CHANGE     0.001f
#define SMALLEST_PART       0.002f          // of the range

typedef struct
{
    uint32_t version;
    char name[MAX_PRESET_NAME_LENGTH];
    float values[TONEX_PARAM_LAST];
} tMemory;

static const char* TAG = "app_tone_memory";

static tMemory* Memory = NULL;              // protected by the lock of the parameters
static volatile uint16_t loaded = TONE_MEMORY_NO_PRESET;
static char loaded_name[MAX_PRESET_NAME_LENGTH];
static uint16_t unsaved = TONE_MEMORY_NO_PRESET;
static uint32_t change_time;
static uint32_t check_time;
static bool is_tracking = false;
static float pedal_values[TONEX_PARAM_LAST];     // at the time of the question. A scene can be used before the answer
static volatile tToneMemoryResult asked = TONE_MEMORY_SAME;
static volatile uint32_t question_number = 0;

static void make_key(uint16_t preset, char* key)
{
    snprintf(key, KEY_LENGTH, "p%u", (unsigned)(preset % PRESETS));
}

void tone_memory_load(void)
{
    nvs_handle_t handle;

    tone_memory_reset();
    heap_caps_free(Memory);
    Memory = heap_caps_calloc(PRESETS, sizeof(tMemory), MALLOC_CAP_SPIRAM);
    if (Memory == NULL)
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
        size_t length = sizeof(tMemory);

        make_key(preset, key);
        if ((nvs_get_blob(handle, key, (void*)&Memory[preset], &length) != ESP_OK) || (length != sizeof(tMemory))
            || (Memory[preset].version != FORMAT_VERSION))
        {
            memset((void*)&Memory[preset], 0, sizeof(tMemory));
        }
        Memory[preset].name[MAX_PRESET_NAME_LENGTH - 1] = 0;
    }
    nvs_close(handle);
}

void tone_memory_reset(void)
{
    loaded = TONE_MEMORY_NO_PRESET;
    is_tracking = false;
    asked = TONE_MEMORY_SAME;
}

// the pedal and the display round the values
bool tone_memory_is_different(const tModellerParameter* param, float first, float second)
{
    return fabsf(first - second) > fmaxf(SMALLEST_CHANGE, (param->Max - param->Min) * SMALLEST_PART);
}

static bool has_changed(const tModellerParameter* params, const tMemory* memory)
{
    for (uint16_t index = 0; index < TONEX_PARAM_LAST; index++)
    {
        if (tone_memory_is_different(&params[index], params[index].Value, memory->values[index]))
        {
            return true;
        }
    }
    return false;
}

static void copy_tone(const tModellerParameter* params, uint16_t preset)
{
    tMemory* memory = &Memory[preset];

    memory->version = FORMAT_VERSION;
    snprintf(memory->name, sizeof(memory->name), "%s", loaded_name);
    for (uint16_t index = 0; index < TONEX_PARAM_LAST; index++)
    {
        memory->values[index] = params[index].Value;
    }
}

tToneMemoryResult tone_memory_preset_loaded(uint16_t preset, const char* name)
{
    tModellerParameter* params;
    tToneMemoryResult result = TONE_MEMORY_SAME;

    if ((preset == loaded) && (strcmp(name, loaded_name) == 0))
    {
        // sent again. It is followed already, or the question is open
        return result;
    }

    is_tracking = false;
    asked = TONE_MEMORY_SAME;
    loaded = TONE_MEMORY_NO_PRESET;
    if ((Memory == NULL) || (preset >= PRESETS) || (tonex_params_get_locked_access(&params) != ESP_OK))
    {
        return result;
    }

    loaded = preset;
    snprintf(loaded_name, sizeof(loaded_name), "%s", name);
    if (Memory[preset].version == FORMAT_VERSION)
    {
        if (strcmp(Memory[preset].name, loaded_name) != 0)
        {
            result = TONE_MEMORY_REPLACED;
        }
        else if (has_changed(params, &Memory[preset]))
        {
            result = TONE_MEMORY_DIFFERENT;
        }
    }
    tonex_params_release_locked_access();

    // the first time, tracking makes the first copy
    is_tracking = result == TONE_MEMORY_SAME;
    return result;
}

// returns true if there was a change
static bool update(void)
{
    tModellerParameter* params;
    bool is_changed = false;
    uint16_t preset = loaded;       // the USB task can change it while the control task is here

    if (is_tracking && (preset < PRESETS) && (tonex_params_get_locked_access(&params) == ESP_OK))
    {
        is_changed = (Memory[preset].version != FORMAT_VERSION) || has_changed(params, &Memory[preset]);
        if (is_changed)
        {
            copy_tone(params, preset);
            unsaved = preset;
        }
        tonex_params_release_locked_access();
    }
    return is_changed;
}

void tone_memory_update(void)
{
    update();
}

bool tone_memory_take_unsaved(uint16_t* preset)
{
    *preset = unsaved;
    unsaved = TONE_MEMORY_NO_PRESET;
    return *preset != TONE_MEMORY_NO_PRESET;
}

void tone_memory_leave(uint16_t new_preset, bool keep_changes)
{
    if (new_preset == loaded)
    {
        return;
    }
    if (keep_changes)
    {
        update();
    }
    tone_memory_reset();
}

bool tone_memory_track(uint16_t active_preset, uint32_t time_ms, uint16_t* preset_to_save)
{

    // the parameters are those of the loaded preset until the details of the next one arrive
    if ((active_preset == loaded) && (time_ms - check_time >= CHECK_PERIOD_MS))
    {
        check_time = time_ms;
        if (update())
        {
            change_time = time_ms;
        }
    }

    if ((unsaved != TONE_MEMORY_NO_PRESET) && ((active_preset != unsaved) || (time_ms - change_time >= QUIET_TIME_MS)))
    {
        return tone_memory_take_unsaved(preset_to_save);
    }
    return false;
}

bool tone_memory_keep_pedal(uint16_t preset)
{
    tModellerParameter* params;

    if ((Memory == NULL) || (preset != loaded) || (tonex_params_get_locked_access(&params) != ESP_OK))
    {
        return false;
    }
    copy_tone(params, preset);
    tonex_params_release_locked_access();
    asked = TONE_MEMORY_SAME;
    is_tracking = true;
    return true;
}

void tone_memory_ask(tToneMemoryResult question)
{
    tModellerParameter* params;

    if (tonex_params_get_locked_access(&params) != ESP_OK)
    {
        // it is asked the next time
        return;
    }
    for (uint16_t index = 0; index < TONEX_PARAM_LAST; index++)
    {
        pedal_values[index] = params[index].Value;
    }
    tonex_params_release_locked_access();
    question_number++;
    asked = question;
}

void tone_memory_stop_asking(void) { asked = TONE_MEMORY_SAME; }
uint32_t tone_memory_get_question_number(void) { return question_number; }
void tone_memory_follow(void) { is_tracking = loaded != TONE_MEMORY_NO_PRESET; }

tToneMemoryResult tone_memory_get_question(uint16_t* preset)
{
    *preset = loaded;
    return asked;
}

bool tone_memory_get(uint16_t preset, float* values)
{
    tModellerParameter* params;

    if ((Memory == NULL) || (preset >= PRESETS) || (tonex_params_get_locked_access(&params) != ESP_OK))
    {
        return false;
    }
    bool is_valid = Memory[preset].version == FORMAT_VERSION;
    if (is_valid)
    {
        memcpy((void*)values, (void*)Memory[preset].values, sizeof(Memory[preset].values));
    }
    tonex_params_release_locked_access();
    return is_valid;
}

bool tone_memory_get_pedal(float* values)
{
    tModellerParameter* params;

    if (tonex_params_get_locked_access(&params) != ESP_OK)
    {
        return false;
    }
    memcpy((void*)values, (void*)pedal_values, sizeof(pedal_values));
    tonex_params_release_locked_access();
    return true;
}

void tone_memory_describe(uint16_t preset, char* text, size_t length)
{
    tModellerParameter* params;
    uint16_t count = 0;
    size_t used = 0;

    text[0] = 0;
    if ((Memory == NULL) || (preset >= PRESETS) || (tonex_params_get_locked_access(&params) != ESP_OK))
    {
        return;
    }
    for (uint16_t index = 0; index < TONEX_PARAM_LAST; index++)
    {
        if (tone_memory_is_different(&params[index], pedal_values[index], Memory[preset].values[index]) && (++count <= DESCRIBED) && (used < length))
        {
            used += snprintf(&text[used], length - used, "%s%s", (count > 1) ? ", " : "", params[index].Name);
        }
    }
    tonex_params_release_locked_access();
    if ((count > DESCRIBED) && (used < length))
    {
        snprintf(&text[used], length - used, " +%u", (unsigned)(count - DESCRIBED));
    }
}

esp_err_t tone_memory_save(uint16_t preset)
{
    static tMemory copy;
    tModellerParameter* params;
    nvs_handle_t handle;
    char key[KEY_LENGTH];

    if ((Memory == NULL) || (preset >= PRESETS) || (tonex_params_get_locked_access(&params) != ESP_OK))
    {
        return ESP_FAIL;
    }
    copy = Memory[preset];
    tonex_params_release_locked_access();

    make_key(preset, key);
    esp_err_t err = nvs_open_from_partition(PARTITION, NVS_NAMESPACE, NVS_READWRITE, &handle);
    if (err == ESP_OK)
    {
        err = nvs_set_blob(handle, key, (void*)&copy, sizeof(copy));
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
