#include "protocol.h"

static const u32 source_masks[PADLINK_BUTTON_SOURCE_COUNT] =
{
	0, KEY_A, KEY_B, KEY_X, KEY_Y, KEY_L, KEY_R, KEY_SELECT,
	KEY_START, KEY_DUP, KEY_DDOWN, KEY_DLEFT, KEY_DRIGHT
};

static const u32 target_masks[PADLINK_BUTTON_TARGET_COUNT] =
{
	SW_A, SW_B, SW_X, SW_Y, SW_L, SW_R, SW_ZL, SW_ZR,
	SW_PLUS, SW_MINUS, SW_DPAD_UP, SW_DPAD_DOWN,
	SW_DPAD_LEFT, SW_DPAD_RIGHT
};

#include "virtual_pad.h"

#define TOUCH_STICK_CENTER_X 160
#define TOUCH_STICK_CENTER_Y 120
#define TOUCH_STICK_RADIUS 90

static int clamp_touch_axis(int value)
{
    if (value > TOUCH_STICK_RADIUS)
        return TOUCH_STICK_RADIUS;
    if (value < -TOUCH_STICK_RADIUS)
        return -TOUCH_STICK_RADIUS;
    return value;
}

static s32 normalize_axis(int value, int input_max,
    int deadzone_percent, int sensitivity_percent)
{
    int magnitude;
    int deadzone;
    int output;

    if (input_max <= 0)
        return 0;
    if (value > input_max)
        value = input_max;
    if (value < -input_max)
        value = -input_max;

    if (deadzone_percent < 0)
        deadzone_percent = 0;
    if (deadzone_percent > 40)
        deadzone_percent = 40;
    if (sensitivity_percent < 50)
        sensitivity_percent = 50;
    if (sensitivity_percent > 150)
        sensitivity_percent = 150;

    magnitude = value < 0 ? -value : value;
    deadzone = input_max * deadzone_percent / 100;
    if (magnitude <= deadzone)
        return 0;

    output = (magnitude - deadzone) * 32767 / (input_max - deadzone);
    output = output * sensitivity_percent / 100;
    if (output > 32767)
        output = 32767;
    return value < 0 ? -output : output;
}

payload transform_input_for_switch(u32 keys, circlePosition circle_pad,
    circlePosition cstick_pad, touchPosition touch, bool touch_active,
    bool cstick_available, const padlink_settings_t *settings)
{
    payload transformed_input;
    unsigned int i;
    int deadzone = settings != NULL ? settings->analog_deadzone : 8;
    int sensitivity = settings != NULL ? settings->analog_sensitivity : 100;

    transformed_input.analog_left_x = normalize_axis(
        circle_pad.dx, 156, deadzone, sensitivity);
    transformed_input.analog_left_y = normalize_axis(
        circle_pad.dy, 156, deadzone, sensitivity);

    if (settings != NULL
        && settings->touchscreen_right_stick == PADLINK_TOUCH_MODE_RIGHT_STICK
        && touch_active)
    {
        int touch_x = clamp_touch_axis((int)touch.px - TOUCH_STICK_CENTER_X);
        int touch_y = clamp_touch_axis(TOUCH_STICK_CENTER_Y - (int)touch.py);

        transformed_input.analog_right_x = normalize_axis(
            touch_x, TOUCH_STICK_RADIUS, deadzone, sensitivity);
        transformed_input.analog_right_y = normalize_axis(
            touch_y, TOUCH_STICK_RADIUS, deadzone, sensitivity);
    }
    else if (settings != NULL
        && settings->touchscreen_right_stick == PADLINK_TOUCH_MODE_CSTICK
        && cstick_available)
    {
        transformed_input.analog_right_x = normalize_axis(
            cstick_pad.dx, 156, deadzone, sensitivity);
        transformed_input.analog_right_y = normalize_axis(
            cstick_pad.dy, 156, deadzone, sensitivity);
    }
    else
    {
        transformed_input.analog_right_x = 0;
        transformed_input.analog_right_y = 0;
    }

    transformed_input.keys = 0;
    if (settings != NULL)
    {
        for (i = 0; i < PADLINK_BUTTON_TARGET_COUNT; i++)
        {
            u8 source = settings->button_map[i];

            if (source > PADLINK_SOURCE_NONE
                && source < PADLINK_BUTTON_SOURCE_COUNT
                && (keys & source_masks[source]))
                transformed_input.keys |= target_masks[i];
        }

        if (touch_active
            && settings->touchscreen_right_stick == PADLINK_TOUCH_MODE_VIRTUAL_PAD)
            transformed_input.keys |= padlink_virtual_pad_key_at(touch.px, touch.py);
    }

    return transformed_input;
}
