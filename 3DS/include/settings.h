#ifndef PADLINK_SETTINGS_H
# define PADLINK_SETTINGS_H

#include <3ds.h>
#include <stdbool.h>
#include <stdint.h>

#define PADLINK_BUTTON_TARGET_COUNT 14
#define PADLINK_BUTTON_SOURCE_COUNT 13
#define PADLINK_THEME_COUNT 5

#define PADLINK_TOUCH_MODE_OFF 0
#define PADLINK_TOUCH_MODE_RIGHT_STICK 1
#define PADLINK_TOUCH_MODE_VIRTUAL_PAD 2
#define PADLINK_TOUCH_MODE_CSTICK 3
#define PADLINK_STICK_DEADZONE_MAX 40
#define PADLINK_STICK_SENSITIVITY_MIN 50
#define PADLINK_STICK_SENSITIVITY_MAX 150
#define PADLINK_CONTROLLER_SKIN_COUNT 6

#define PADLINK_MENU_DISPLAY_BOTH 0
#define PADLINK_MENU_DISPLAY_TOP 1
#define PADLINK_MENU_DISPLAY_BOTTOM 2

typedef enum
{
	PADLINK_THEME_NINTENDO = 0,
	PADLINK_THEME_GAMECUBE,
	PADLINK_THEME_LIGHT,
	PADLINK_THEME_DARK,
	PADLINK_THEME_OLED
} padlink_theme_id_t;

typedef enum
{
	PADLINK_SOURCE_NONE = 0,
	PADLINK_SOURCE_A,
	PADLINK_SOURCE_B,
	PADLINK_SOURCE_X,
	PADLINK_SOURCE_Y,
	PADLINK_SOURCE_L,
	PADLINK_SOURCE_R,
	PADLINK_SOURCE_SELECT,
	PADLINK_SOURCE_START,
	PADLINK_SOURCE_UP,
	PADLINK_SOURCE_DOWN,
	PADLINK_SOURCE_LEFT,
	PADLINK_SOURCE_RIGHT
} padlink_button_source_t;

typedef struct
{
	u8 profile;
	u8 touchscreen_right_stick; /* 0=off, 1=touch stick, 2=virtual pad, 3=C-Stick */
	u8 analog_deadzone;          /* 0..40 percent */
	u8 analog_sensitivity;       /* 50..150 percent */
	u8 custom_mapping;
	u8 menu_display;
	u8 blackout_unused;
	u8 theme;
	u8 controller_skin;
	u8 button_map[PADLINK_BUTTON_TARGET_COUNT];
} padlink_settings_t;

void padlink_settings_defaults(padlink_settings_t *settings);
void padlink_settings_load(padlink_settings_t *settings);
void padlink_settings_save(const padlink_settings_t *settings);
bool padlink_menu_run(padlink_settings_t *settings);

#endif
