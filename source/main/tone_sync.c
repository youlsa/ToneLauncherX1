#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"
#include "control.h"
#include "event_log.h"
#include "solo_boost.h"
#include "tone_memory.h"
#include "tone_scenes.h"
#include "tone_snapshot.h"
#include "tone_sync.h"

static void use_pedal_tone(uint16_t preset)
{
    if (tone_memory_keep_pedal(preset))
    {
        event_log_add(LOG_PEDAL_TONE_USED, preset);
    }
}

static void send_controller_tone(uint16_t preset)
{
    tone_memory_stop_asking();
    if (tone_snapshot_start_memory(preset))
    {
        event_log_add(LOG_CONTROLLER_TONE_USED, preset);
        tone_memory_follow();
    }
}

static void handle_difference(uint16_t preset)
{
    switch (control_get_config_item_int(CONFIG_ITEM_TONE_SYNC))
    {
        case TONE_SYNC_PEDAL:
        {
            use_pedal_tone(preset);
        } break;

        case TONE_SYNC_CONTROLLER:
        {
            send_controller_tone(preset);
        } break;

        default:
        {
            tone_memory_ask(TONE_MEMORY_DIFFERENT);
        } break;
    }
}

void tone_sync_preset_loaded(uint16_t preset, const char* name)
{
    if (tone_snapshot_is_restoring())
    {
        // the same preset was sent again while its values are being changed
        return;
    }

    tToneMemoryResult result = tone_memory_preset_loaded(preset, name);

    if (result == TONE_MEMORY_REPLACED)
    {
        event_log_add(LOG_PRESET_REPLACED, preset);
    }
    if (result == TONE_MEMORY_DIFFERENT)
    {
        event_log_add(LOG_TONE_DIFFERENT, preset);
        handle_difference(preset);
    }
    else if ((result == TONE_MEMORY_REPLACED) && tone_scenes_has_any(preset))
    {
        tone_memory_ask(TONE_MEMORY_REPLACED);
    }
    else if (result == TONE_MEMORY_REPLACED)
    {
        tone_memory_keep_pedal(preset);
    }
}

static void merge_into_scenes(uint16_t preset)
{
    static float old_values[TONEX_PARAM_LAST];
    static float new_values[TONEX_PARAM_LAST];

    if (tone_memory_get(preset, old_values) && tone_memory_get_pedal(new_values) && tone_scenes_merge(preset, old_values, new_values))
    {
        event_log_add(LOG_SCENES_CHANGED, preset);
        control_request_save_scenes(preset);
    }
}

// a half sent scene is the new tone of the pedal, but the tone of the controller has to stay to be sent again
static bool can_keep_changes(void)
{
    return !tone_snapshot_is_restoring() || tone_snapshot_is_scene();
}

void tone_sync_preset_leaving(uint16_t new_preset)
{
    tone_memory_leave(new_preset, can_keep_changes());
}

void tone_sync_backup_restored(void)
{
    // chosen by the user, so it is no difference
    tone_memory_stop_asking();
    tone_memory_follow();
}

void tone_sync_send_failed(void)
{
    if (!can_keep_changes())
    {
        // the last tone stays as it was, and is compared again when the preset is loaded the next time
        tone_memory_reset();
    }
    tone_snapshot_stop();
}

bool tone_sync_take_unsaved(uint16_t* preset)
{
    if (can_keep_changes())
    {
        tone_memory_update();
    }
    return tone_memory_take_unsaved(preset);
}

void tone_sync_answer(uint16_t preset, tToneAnswer answer, uint16_t active_preset)
{
    uint16_t asked_preset;

    if ((tone_memory_get_question(&asked_preset) == TONE_MEMORY_SAME) || (asked_preset != preset) || (active_preset != preset))
    {
        // the preset has changed meanwhile
        return;
    }

    switch (answer)
    {
        case TONE_ANSWER_CONTROLLER:
        {
            send_controller_tone(preset);
        } break;

        case TONE_ANSWER_PEDAL_AND_SCENES:
        {
            merge_into_scenes(preset);
            use_pedal_tone(preset);
        } break;

        case TONE_ANSWER_CLEAR_SCENES:
        {
            tone_scenes_clear(preset);
            event_log_add(LOG_SCENES_CLEARED, preset);
            control_request_save_scenes(preset);
            tone_memory_keep_pedal(preset);
        } break;

        case TONE_ANSWER_PEDAL:
        {
            use_pedal_tone(preset);
        } break;

        case TONE_ANSWER_LATER:
        default:
        {
            tone_memory_stop_asking();
        } break;
    }
}

void tone_sync_run(uint16_t active_preset, uint32_t time_ms)
{
    uint16_t preset;

    solo_boost_track(active_preset, time_ms);
    if (!tone_snapshot_is_restoring() && tone_memory_track(active_preset, time_ms, &preset))
    {
        control_request_save_tone_memory(preset);
    }
}
