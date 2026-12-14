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

static int map(int value, int value_3ds_low, int value_3ds_high,
	int value_switch_low, int value_switch_high)
{
	return (value - value_3ds_low) * (value_switch_high - value_switch_low)
		/ (value_3ds_high - value_3ds_low) + value_switch_low;
}

#define TOUCH_STICK_CENTER_X 160
#define TOUCH_STICK_CENTER_Y 120
#define TOUCH_STICK_RADIUS 90
#define TOUCH_STICK_DEADZONE 6

static int clamp_touch_axis(int value)
{
	if (value > TOUCH_STICK_RADIUS)
		value = TOUCH_STICK_RADIUS;
	if (value < -TOUCH_STICK_RADIUS)
		value = -TOUCH_STICK_RADIUS;
	if (value > -TOUCH_STICK_DEADZONE && value < TOUCH_STICK_DEADZONE)
		return (0);
	return (value);
}

payload	transform_input_for_switch(u32 keys, circlePosition circle_pad,
	touchPosition touch, bool touch_active, const padlink_settings_t *settings)
{
	payload	transformed_input;
	unsigned int i;

	transformed_input.analog_left_x = map(circle_pad.dx, -156, 156, -32767, 32767);
	transformed_input.analog_left_y = map(circle_pad.dy, -156, 156, -32767, 32767);

	// The touchscreen is an optional centered virtual right stick.
	if (touch_active && settings != NULL && settings->touchscreen_right_stick)
	{
		int touch_x = clamp_touch_axis((int)touch.px - TOUCH_STICK_CENTER_X);
		int touch_y = clamp_touch_axis(TOUCH_STICK_CENTER_Y - (int)touch.py);

		transformed_input.analog_right_x = map(touch_x,
			-TOUCH_STICK_RADIUS, TOUCH_STICK_RADIUS, -32767, 32767);
		transformed_input.analog_right_y = map(touch_y,
			-TOUCH_STICK_RADIUS, TOUCH_STICK_RADIUS, -32767, 32767);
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
	}
	return (transformed_input);
}
