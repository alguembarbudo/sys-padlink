#include "protocol.h"

static int map(int value, int value_3ds_low, int value_3ds_high, int value_switch_low, int value_switch_high)
{
	return (value - value_3ds_low) * (value_switch_high - value_switch_low) / (value_3ds_high - value_3ds_low) + value_switch_low;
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
	touchPosition touch, bool touch_active)
{
	payload	transformed_input;

	transformed_input.analog_left_x = map(circle_pad.dx, -156, 156, -32767, 32767);
	transformed_input.analog_left_y = map(circle_pad.dy, -156, 156, -32767, 32767);

	// The bottom touchscreen acts as a centered virtual right stick.
	// Releasing the screen returns the right stick to its neutral position.
	if (touch_active)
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

	transformed_input.keys  = SW_BUTTON_A(keys & KEY_A);
	transformed_input.keys |= SW_BUTTON_B(keys & KEY_B);
	transformed_input.keys |= SW_BUTTON_SELECT(keys & KEY_SELECT);
	transformed_input.keys |= SW_BUTTON_START(keys & KEY_START);
	transformed_input.keys |= SW_BUTTON_DPAD_RIGHT(keys & KEY_DRIGHT);
	transformed_input.keys |= SW_BUTTON_DPAD_LEFT(keys & KEY_DLEFT);
	transformed_input.keys |= SW_BUTTON_DPAD_UP(keys & KEY_DUP);
	transformed_input.keys |= SW_BUTTON_DOWN(keys & KEY_DDOWN);
	transformed_input.keys |= SW_BUTTON_ZR(keys & KEY_R);
	transformed_input.keys |= SW_BUTTON_ZL(keys & KEY_L);
	transformed_input.keys |= SW_BUTTON_X(keys & KEY_X);
	transformed_input.keys |= SW_BUTTON_Y(keys & KEY_Y);

	return (transformed_input);
}
