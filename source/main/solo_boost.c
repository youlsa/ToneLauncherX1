#include <math.h>
#include <stdint.h>
#include "esp_err.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "control.h"
#include "event_log.h"
#include "tonex_params.h"
#include "usb_comms.h"
#include "solo_boost.h"

#define PARTITION           "scenes"
#define NVS_NAMESPACE       "boost"
#define NVS_KEY             "state"
#define NVS_KEY_AMOUNTS     "amounts"
#define SWITCHED_ON         0x80
#define NO_PRESET           UINT32_MAX
#define SMALLEST_BOOST      0.5f
#define SAME_VOLUME         0.3f            // the pedal rounds the volume
#define QUIET_TIME_MS       2000            // so that turning the knob is one write to the flash

static const int Amounts[] = {3, 6, 9};

#define AMOUNT_COUNT        (sizeof(Amounts) / sizeof(Amounts[0]))

static uint8_t settings[MAX_SUPPORTED_PRESETS];     // the index of the amount, and SWITCHED_ON
static uint32_t followed_preset = NO_PRESET;        // the boost is switched as this one had it
static uint32_t switched_preset = NO_PRESET;        // the last one that was switched by the user
static bool is_boosted = false;
static bool is_unverified = false;          // the volume of the pedal isn't known yet
static float normal_volume;
static float boosted_volume;
static bool is_unsaved = false;
static bool is_sending = false;             // the pedal hasn't confirmed the last switching
static bool was_boosted;                    // before it
static float volume_before;
static float normal_before;
static float boosted_before;
static float sent_volume;
static uint32_t change_time;

typedef struct
{
    float normal_volume;
    float boosted_volume;
    uint32_t is_boosted;
} tSavedBoost;

static const char* TAG = "app_boost";

static uint32_t get_preset(void)
{
    uint32_t preset = control_get_current_preset_index();

    return (preset < MAX_SUPPORTED_PRESETS) ? preset : 0;
}

static int get_amount(uint32_t preset)
{
    return Amounts[settings[preset] & ~SWITCHED_ON];
}

static void remember_switch(uint32_t preset, bool is_on)
{
    uint8_t setting = (settings[preset] & ~SWITCHED_ON) | (is_on ? SWITCHED_ON : 0);

    if (setting != settings[preset])
    {
        settings[preset] = setting;
        control_request_save_boost();
    }
}

void solo_boost_load(void)
{
    nvs_handle_t handle;
    tSavedBoost saved = {0};
    size_t length = sizeof(saved);
    uint8_t saved_settings[MAX_SUPPORTED_PRESETS];
    size_t settings_length = sizeof(saved_settings);

    if (nvs_open_from_partition(PARTITION, NVS_NAMESPACE, NVS_READONLY, &handle) != ESP_OK)
    {
        // nothing was saved yet
        return;
    }
    if ((nvs_get_blob(handle, NVS_KEY, (void*)&saved, &length) == ESP_OK) && (length == sizeof(saved)) && (saved.is_boosted == 1))
    {
        normal_volume = saved.normal_volume;
        boosted_volume = saved.boosted_volume;
        is_boosted = true;
        is_unverified = true;
    }
    if ((nvs_get_blob(handle, NVS_KEY_AMOUNTS, (void*)saved_settings, &settings_length) == ESP_OK) && (settings_length == sizeof(saved_settings)))
    {
        for (uint16_t preset = 0; preset < MAX_SUPPORTED_PRESETS; preset++)
        {
            settings[preset] = ((saved_settings[preset] & ~SWITCHED_ON) < AMOUNT_COUNT) ? saved_settings[preset] : 0;
        }
    }
    nvs_close(handle);
}

esp_err_t solo_boost_save(void)
{
    nvs_handle_t handle;
    tSavedBoost saved = {.normal_volume = normal_volume, .boosted_volume = boosted_volume, .is_boosted = is_boosted};
    esp_err_t err = nvs_open_from_partition(PARTITION, NVS_NAMESPACE, NVS_READWRITE, &handle);

    if (err == ESP_OK)
    {
        err = nvs_set_blob(handle, NVS_KEY, (void*)&saved, sizeof(saved));
        if (err == ESP_OK)
        {
            err = nvs_set_blob(handle, NVS_KEY_AMOUNTS, (void*)settings, sizeof(settings));
        }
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

void solo_boost_pedal_connected(void)
{
    is_unverified = is_boosted;
    is_sending = false;
    followed_preset = NO_PRESET;
}

void solo_boost_send_failed(void)
{
    if (!is_sending)
    {
        return;
    }
    is_sending = false;
    is_boosted = was_boosted;
    normal_volume = normal_before;
    boosted_volume = boosted_before;
    if (switched_preset != NO_PRESET)
    {
        remember_switch(switched_preset, is_boosted);
    }
    control_request_save_boost();
}

// the pedal hasn't got the new volume yet
static bool is_waiting(float volume)
{
    return is_sending && (fabsf(volume - volume_before) < SAME_VOLUME) && (fabsf(volume - sent_volume) >= SAME_VOLUME);
}

void solo_boost_volume_received(float volume)
{
    is_sending = is_waiting(volume);
    if (!is_unverified)
    {
        return;
    }
    is_unverified = false;
    if (fabsf(volume - boosted_volume) < SAME_VOLUME)
    {
        event_log_add(LOG_BOOST_LEFT_ON, 0);
    }
    else
    {
        is_boosted = false;
        control_request_save_boost();
    }
}

static bool get_volume(float* volume, float* min, float* max)
{
    tModellerParameter* params;

    if (tonex_params_get_locked_access(&params) != ESP_OK)
    {
        return false;
    }
    *volume = params[TONEX_GLOBAL_MASTER_VOLUME].Value;
    *min = params[TONEX_GLOBAL_MASTER_VOLUME].Min;
    *max = params[TONEX_GLOBAL_MASTER_VOLUME].Max;
    tonex_params_release_locked_access();
    return true;
}

// the volume can be turned while it is on. Both volumes follow, so that the pedal is recognized after a loss of power
static void track_volume(uint32_t time_ms)
{
    float volume;
    float min;
    float max;

    if (is_boosted && !is_unverified && get_volume(&volume, &min, &max) && !is_waiting(volume))
    {
        // the old volume means that the pedal hasn't confirmed the boost yet
        if ((fabsf(volume - boosted_volume) >= SAME_VOLUME) && (fabsf(volume - normal_volume) >= SAME_VOLUME))
        {
            normal_volume += volume - boosted_volume;
            boosted_volume = volume;
            is_unsaved = true;
            change_time = time_ms;
        }
        if (is_unsaved && (time_ms - change_time >= QUIET_TIME_MS))
        {
            is_unsaved = false;
            control_request_save_boost();
        }
    }
}

bool solo_boost_is_on(void)
{
    return is_boosted;
}

int solo_boost_get_amount(void)
{
    return is_boosted ? (int)lroundf(boosted_volume - normal_volume) : get_amount(get_preset());
}

void solo_boost_next_amount(void)
{
    if (!is_boosted)
    {
        uint8_t* setting = &settings[get_preset()];
        *setting = ((*setting & ~SWITCHED_ON) + 1) % AMOUNT_COUNT;
        control_request_save_boost();
    }
}

static void send_volume(bool is_on, float normal, float target, float volume)
{
    // before it is sent, as it can fail at once
    if (!is_sending)
    {
        was_boosted = is_boosted;
        volume_before = volume;
        normal_before = normal_volume;
        boosted_before = boosted_volume;
    }
    is_sending = true;
    sent_volume = target;
    is_boosted = is_on;
    if (is_on)
    {
        normal_volume = normal;
        boosted_volume = target;
    }
    is_unverified = false;
    is_unsaved = false;
    usb_modify_parameter(TONEX_GLOBAL_MASTER_VOLUME, target);
    control_request_save_boost();
}

// the volume without the boost
static float get_normal_volume(float volume)
{
    if (!is_boosted)
    {
        // switched off just before: the volume here is still the louder one
        return is_waiting(volume) ? sent_volume : volume;
    }
    // keep a change that was made meanwhile. The old volume means that the pedal hasn't confirmed the boost yet
    bool is_untouched = is_unverified || is_waiting(volume) || (fabsf(volume - boosted_volume) < SAME_VOLUME) || (fabsf(volume - normal_volume) < SAME_VOLUME);
    return is_untouched ? normal_volume : volume - (boosted_volume - normal_volume);
}

static bool switch_boost(bool is_on, uint32_t preset)
{
    float volume;
    float min;
    float max;

    if (!is_on && !is_boosted)
    {
        return true;
    }
    if (!get_volume(&volume, &min, &max))
    {
        return false;
    }

    float normal = get_normal_volume(volume);
    if (!is_on)
    {
        send_volume(false, normal, fmaxf(normal, min), volume);
        return true;
    }

    float target = fminf(normal + get_amount(preset), max);
    if (target - normal < SMALLEST_BOOST)
    {
        return false;
    }
    if (!is_boosted || (fabsf(target - normal - (boosted_volume - normal_volume)) >= SAME_VOLUME))
    {
        send_volume(true, normal, target, volume);
    }
    return true;
}

bool solo_boost_set(bool is_on)
{
    uint32_t preset = get_preset();

    if ((is_on != is_boosted) && !switch_boost(is_on, preset))
    {
        return false;
    }
    switched_preset = preset;
    remember_switch(preset, is_boosted);
    return true;
}

// Switches it as the new preset had it. The preset is known here before the screen shows it, so this waits for both
static void follow_preset(uint32_t preset)
{
    if (is_unverified || (preset == followed_preset) || (preset != get_preset()))
    {
        return;
    }

    bool is_first = followed_preset == NO_PRESET;
    followed_preset = preset;
    if (is_first && !is_boosted)
    {
        // nobody expects a louder volume from connecting the pedal
        remember_switch(preset, false);
        return;
    }
    switched_preset = NO_PRESET;
    switch_boost((settings[preset] & SWITCHED_ON) != 0, preset);
}

void solo_boost_track(uint32_t preset, uint32_t time_ms)
{
    follow_preset(preset);
    track_volume(time_ms);
}
