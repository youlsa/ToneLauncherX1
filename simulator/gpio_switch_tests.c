// Exercise the real compact-board readers and handlers with active-low pins.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "control_stubs.h"
#include "../source/main/footswitches.c"

#if CONFIG_BOARD_WS35B
static const int expected[] = {38, 39, 40, 41};
#else
static const int expected[] = {5, 6, 7, 15};
#endif

static unsigned pressed;
static gpio_config_t configured;

int gpio_config(const gpio_config_t* pins)
{
    configured = *pins;
    return ESP_OK;
}

int gpio_get_level(gpio_num_t pin)
{
    for (int i = 0; i < 4; i++)
        if (pin == expected[i]) return !(pressed & (1U << i));
    check(false, "unexpected GPIO");
    return 1;
}

static void set_layout(int mode)
{
    control_set_config_item_int(CONFIG_ITEM_FOOTSWITCH_MODE, mode);
    control_drain();
    footswitches_init(NULL, NULL);
    configure_switches();
    sample_direct_switches();
}

static void sample(unsigned switches, int count)
{
    pressed = switches;
    for (int i = 0; i < count; i++)
        poll_onboard_switches();
    control_drain();
}

void test_inputs(void)
{
    control_set_usb_status(1);
    control_sync_preset_details(7, "NAME");
    control_drain();
    pressed = 1;
    set_layout(FOOTSWITCH_LAYOUT_1X2);
    uint64_t mask = 0;
    for (int i = 0; i < 4; i++) mask |= 1ULL << expected[i];
    check(configured.pin_bit_mask == mask && configured.mode == GPIO_MODE_INPUT &&
        configured.pull_up_en == GPIO_PULLUP_ENABLE && configured.pull_down_en == GPIO_PULLDOWN_DISABLE,
        "four connector pins configured as inputs with pull-ups");
    uint32_t requests = fake_system.preset_requests;
    sample(1, 500);
    check(fake_system.preset_requests == requests, "held at boot waits for release");
    sample(0, 10);
    check(fake_system.preset_requests == requests, "idle high does nothing");
    sample(1, 500);
    check(fake_system.preset == 6 && fake_system.preset_requests == requests + 1, "hold first for one previous");
    sample(0, 6);
    sample(2, 20);
    check(fake_system.preset == 8 && fake_system.preset_requests == requests + 2, "second is next");
    sample(0, 6);

    for (int n = 3; n <= 4; n++)
    {
        set_layout(n == 3 ? FOOTSWITCH_LAYOUT_1X3 : FOOTSWITCH_LAYOUT_1X4);
        check(footswitches_follow_preset(7) == 7 / n, "shown bank matches GPIO layout");
        check(FootswitchControl.Handlers[FOOTSWITCH_HANDLER_EXTERNAL_PRESETS].current_bank == 1,
            "SX1509 keeps its own four-slot banks");
        requests = fake_system.preset_requests;
        sample(1, 1);
        sample(3, 3);
        sample(2, 1);
        sample(0, 1);
        check(fake_system.preset_requests == requests, "bank chord suppresses single preset");
        sample(1U << (n - 1), 2);
        sample(0, 1);
        check(fake_system.preset == (7 / n) * n - 1, "last slot of previous bank");
        sample(3U << (n - 2), 2);
        sample(0, 1);
        sample(1, 2);
        sample(0, 1);
        check(fake_system.preset == (7 / n) * n, "first slot after bank up");
    }

    control_set_config_item_int(CONFIG_ITEM_INT_FOOTSW_EFFECT1_SW, 3);
    control_set_config_item_int(CONFIG_ITEM_INT_FOOTSW_EFFECT1_CC, 14);
    set_layout(FOOTSWITCH_LAYOUT_1X4);
    uint32_t changes = fake_system.param_changes;
    sample(8, 2);
    sample(0, 2);
    check(fake_system.param_changes == changes, "preset takes priority over effect");
    set_layout(FOOTSWITCH_LAYOUT_1X2);
    requests = fake_system.preset_requests;
    sample(8, 10);
    sample(0, 1);
    check(fake_system.param_changes == changes + 1 && fake_system.preset_requests == requests,
        "fourth switch toggles one effect with two preset switches");
    set_layout(FOOTSWITCH_LAYOUT_DISABLED);
    sample(1, 5);
    sample(0, 5);
    check(fake_system.preset_requests == requests, "disabled preset layout ignores switch one");
    set_layout(FOOTSWITCH_LAYOUT_2X4);
    check(FootswitchControl.onboard_switch_mode == FOOTSWITCH_LAYOUT_DISABLED, "unsupported layout ignored");

    // Switching preset layouts must not erase the effect assignments.
    for (unsigned i = 0; i < 4; i++)
    {
        control_set_config_item_int(CONFIG_ITEM_INT_FOOTSW_EFFECT1_SW + i * 4, i);
        control_set_config_item_int(CONFIG_ITEM_INT_FOOTSW_EFFECT1_CC + i * 4, 14);
    }
    control_save_user_data(1);
    control_drain();
    restart_board();
    control_set_usb_status(1);
    control_drain();
    footswitches_init(NULL, NULL);
    configure_switches();
    sample(0, 1);
    changes = fake_system.param_changes;
    requests = fake_system.preset_requests;
    for (unsigned i = 0; i < 4; i++)
    {
        sample(1U << i, 5);
        sample(0, 1);
    }
    check(fake_system.param_changes == changes + 4 && fake_system.preset_requests == requests,
        "four effect-only switches survive save and restart");
}
