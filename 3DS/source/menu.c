#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#include <3ds.h>
#include "drawing.h"
#include "buttons.h"
#include "settings.h"
#include "theme.h"

#define SETTINGS_PATH "sdmc:/3ds/padlink.cfg"

static const char *profile_names[] =
{
	"STANDARD PRO",
	"A / B SWAP",
	"X / Y SWAP"
};

static const char *display_names[] =
{
	"BOTH",
	"TOP",
	"BOTTOM"
};

static const char *target_names[PADLINK_BUTTON_TARGET_COUNT] =
{
	"A", "B", "X", "Y", "L", "R", "ZL", "ZR",
	"PLUS", "MINUS", "DPAD UP", "DPAD DOWN", "DPAD LEFT", "DPAD RIGHT"
};

static const char *source_names[PADLINK_BUTTON_SOURCE_COUNT] =
{
	"NONE", "A", "B", "X", "Y", "L", "R", "SELECT", "START",
	"UP", "DOWN", "LEFT", "RIGHT"
};

static void draw_theme_text_v(const padlink_settings_t *settings,
	gfxScreen_t screen, int x, int y, const padlink_color_t *color,
	const char *format, va_list args)
{
	const padlink_palette_t *palette = padlink_theme_get(settings->theme);
	char line[256];

	vsnprintf(line, sizeof(line), format, args);
	drawStringScreenColor(screen, x, y, color->r, color->g, color->b,
		palette->shadow.r, palette->shadow.g, palette->shadow.b, "%s", line);
}

static void draw_theme_text(const padlink_settings_t *settings,
	gfxScreen_t screen, int x, int y, const char *format, ...)
{
	const padlink_palette_t *palette = padlink_theme_get(settings->theme);
	va_list args;

	va_start(args, format);
	draw_theme_text_v(settings, screen, x, y, &palette->text, format, args);
	va_end(args);
}

static void draw_menu_row_text(const padlink_settings_t *settings,
	gfxScreen_t screen, bool selected, int x, int y, const char *format, ...)
{
	const padlink_palette_t *palette = padlink_theme_get(settings->theme);
	va_list args;

	va_start(args, format);
	draw_theme_text_v(settings, screen, x, y,
		selected ? &palette->selected_text : &palette->text, format, args);
	va_end(args);
}

static void fill_theme_screen(const padlink_settings_t *settings,
	gfxScreen_t screen)
{
	const padlink_palette_t *palette = padlink_theme_get(settings->theme);

	clearScreenColorOn(screen, palette->background.r,
		palette->background.g, palette->background.b);
}

static bool screen_is_selected(const padlink_settings_t *settings,
	gfxScreen_t screen)
{
	if (settings->menu_display == PADLINK_MENU_DISPLAY_BOTH)
		return true;
	if (settings->menu_display == PADLINK_MENU_DISPLAY_TOP)
		return screen == GFX_TOP;
	return screen == GFX_BOTTOM;
}

static gfxScreen_t inactive_screen(const padlink_settings_t *settings)
{
	return settings->menu_display == PADLINK_MENU_DISPLAY_TOP
		? GFX_BOTTOM : GFX_TOP;
}

static void draw_inactive_screen(const padlink_settings_t *settings)
{
	gfxScreen_t screen;
	u16 height = 0;
	const padlink_palette_t *palette = padlink_theme_get(settings->theme);

	if (settings->menu_display == PADLINK_MENU_DISPLAY_BOTH)
		return ;
	screen = inactive_screen(settings);
	fill_theme_screen(settings, screen);
	if (settings->blackout_unused)
		return ;
	gfxGetFramebuffer(screen, GFX_LEFT, NULL, &height);
	drawBoxScreen(screen, 8, 8, height - 16, 26,
		palette->header.r, palette->header.g, palette->header.b);
	draw_theme_text(settings, screen, 16, 17, "SYS-PADLINK");
	draw_theme_text(settings, screen, 14, 60, "MENU ON %s SCREEN",
		settings->menu_display == PADLINK_MENU_DISPLAY_TOP ? "TOP" : "BOTTOM");
	draw_theme_text(settings, screen, 14, 84, "Use the other display");
	draw_theme_text(settings, screen, 14, 100, "for controller setup.");
	draw_theme_text(settings, screen, 14, 144, "BLACKOUT UNUSED: OFF");
}

static void apply_profile(padlink_settings_t *settings, u8 profile)
{
	static const u8 standard[PADLINK_BUTTON_TARGET_COUNT] =
	{
		PADLINK_SOURCE_A, PADLINK_SOURCE_B, PADLINK_SOURCE_X, PADLINK_SOURCE_Y,
		PADLINK_SOURCE_NONE, PADLINK_SOURCE_NONE, PADLINK_SOURCE_L, PADLINK_SOURCE_R,
		PADLINK_SOURCE_START, PADLINK_SOURCE_SELECT,
		PADLINK_SOURCE_UP, PADLINK_SOURCE_DOWN,
		PADLINK_SOURCE_LEFT, PADLINK_SOURCE_RIGHT
	};

	if (profile >= 3)
		profile = 0;
	memcpy(settings->button_map, standard, sizeof(standard));
	if (profile == 1)
	{
		settings->button_map[0] = PADLINK_SOURCE_B;
		settings->button_map[1] = PADLINK_SOURCE_A;
	}
	else if (profile == 2)
	{
		settings->button_map[2] = PADLINK_SOURCE_Y;
		settings->button_map[3] = PADLINK_SOURCE_X;
	}
	settings->profile = profile;
	settings->custom_mapping = 0;
}

void padlink_settings_defaults(padlink_settings_t *settings)
{
	if (settings == NULL)
		return ;
	memset(settings, 0, sizeof(*settings));
	settings->touchscreen_right_stick = 1;
	settings->menu_display = PADLINK_MENU_DISPLAY_BOTH;
	settings->blackout_unused = 0;
	settings->theme = PADLINK_THEME_NINTENDO;
	apply_profile(settings, 0);
}

void padlink_settings_load(padlink_settings_t *settings)
{
	FILE *file;
	char line[160];
	char *token;
	unsigned int parsed_value;
	unsigned int index;
	unsigned long parsed;
	u8 saved_map[PADLINK_BUTTON_TARGET_COUNT];
	bool map_loaded = false;

	if (settings == NULL)
		return ;
	file = fopen(SETTINGS_PATH, "r");
	if (file == NULL)
		return ;
	while (fgets(line, sizeof(line), file) != NULL)
	{
		if (strncmp(line, "profile=", 8) == 0)
		{
			if (sscanf(line + 8, "%u", &parsed_value) == 1 && parsed_value < 3)
				settings->profile = (u8)parsed_value;
		}
		else if (strncmp(line, "touchscreen_right_stick=", 24) == 0)
		{
			if (sscanf(line + 24, "%u", &parsed_value) == 1)
				settings->touchscreen_right_stick = parsed_value ? 1 : 0;
		}
		else if (strncmp(line, "custom_mapping=", 15) == 0)
		{
			if (sscanf(line + 15, "%u", &parsed_value) == 1)
				settings->custom_mapping = parsed_value ? 1 : 0;
		}
		else if (strncmp(line, "menu_display=", 13) == 0)
		{
			if (sscanf(line + 13, "%u", &parsed_value) == 1
				&& parsed_value <= PADLINK_MENU_DISPLAY_BOTTOM)
				settings->menu_display = (u8)parsed_value;
		}
		else if (strncmp(line, "theme=", 6) == 0)
		{
			if (sscanf(line + 6, "%u", &parsed_value) == 1
				&& parsed_value < PADLINK_THEME_COUNT)
				settings->theme = (u8)parsed_value;
		}
		else if (strncmp(line, "blackout_unused=", 16) == 0)
		{
			if (sscanf(line + 16, "%u", &parsed_value) == 1)
				settings->blackout_unused = parsed_value ? 1 : 0;
		}
		else if (strncmp(line, "map=", 4) == 0)
		{
			index = 0;
			token = strtok(line + 4, ",\r\n");
			while (token != NULL && index < PADLINK_BUTTON_TARGET_COUNT)
			{
				parsed = strtoul(token, NULL, 10);
				if (parsed >= PADLINK_BUTTON_SOURCE_COUNT)
					break ;
				saved_map[index++] = (u8)parsed;
				token = strtok(NULL, ",\r\n");
			}
			if (index == PADLINK_BUTTON_TARGET_COUNT)
				map_loaded = true;
			else
				map_loaded = false;
		}
	}
	fclose(file);
	if (map_loaded)
		memcpy(settings->button_map, saved_map, sizeof(saved_map));
	else
		apply_profile(settings, settings->profile);
}

void padlink_settings_save(const padlink_settings_t *settings)
{
	FILE *file;
	unsigned int i;

	if (settings == NULL)
		return ;
	file = fopen(SETTINGS_PATH, "w");
	if (file == NULL)
		return ;
	fprintf(file, "profile=%u\n", (unsigned int)settings->profile);
	fprintf(file, "touchscreen_right_stick=%u\n",
		(unsigned int)settings->touchscreen_right_stick);
	fprintf(file, "custom_mapping=%u\n", (unsigned int)settings->custom_mapping);
	fprintf(file, "menu_display=%u\n", (unsigned int)settings->menu_display);
	fprintf(file, "blackout_unused=%u\n", (unsigned int)settings->blackout_unused);
	fprintf(file, "theme=%u\n", (unsigned int)settings->theme);
	fprintf(file, "map=");
	for (i = 0; i < PADLINK_BUTTON_TARGET_COUNT; i++)
		fprintf(file, "%s%u", i == 0 ? "" : ",",
			(unsigned int)settings->button_map[i]);
	fprintf(file, "\n");
	fclose(file);
}

static u16 menu_logical_width(gfxScreen_t screen)
{
	u16 width = 0;

	/* libctru exposes the rotated framebuffer dimensions; height is UI width. */
	gfxGetFramebuffer(screen, GFX_LEFT, NULL, &width);
	return width;
}

static void draw_menu_header(const padlink_settings_t *settings,
	gfxScreen_t screen, const char *title)
{
	const padlink_palette_t *palette = padlink_theme_get(settings->theme);
	u16 width = menu_logical_width(screen);

	clearScreenColorOn(screen, palette->panel.r,
		palette->panel.g, palette->panel.b);
	drawBoxScreen(screen, 0, 0, width, 4,
		palette->background.r, palette->background.g, palette->background.b);
	drawBoxScreen(screen, 0, 236, width, 4,
		palette->background.r, palette->background.g, palette->background.b);
	drawBoxScreen(screen, 0, 4, 4, 232,
		palette->background.r, palette->background.g, palette->background.b);
	drawBoxScreen(screen, width - 4, 4, 4, 232,
		palette->background.r, palette->background.g, palette->background.b);
	drawBoxScreen(screen, 5, 5, width - 10, 25,
		palette->header.r, palette->header.g, palette->header.b);
	drawBoxScreen(screen, 5, 5, 4, 25,
		palette->accent.r, palette->accent.g, palette->accent.b);
	draw_menu_row_text(settings, screen, true, 15, 13, "%s", title);
	drawBoxScreen(screen, 8, 231, width - 16, 1,
		palette->border.r, palette->border.g, palette->border.b);
}

static void draw_main_overview_on_screen(const padlink_settings_t *settings,
	int selected, gfxScreen_t screen)
{
	static const char *item_names[10] =
	{
		"START PADLINK", "PROFILE", "BUTTON MAPPING", "TOUCH RIGHT STICK",
		"MENU SCREEN", "BLACKOUT UNUSED", "THEME", "INPUT TEST",
		"SAVE SETTINGS", "EXIT"
	};
	static const char *item_descriptions[10] =
	{
		"Connect this 3DS to your Nintendo Switch.",
		"Choose a preset for the controller buttons.",
		"Customize every Switch button individually.",
		"Use the touchscreen as the right analog stick.",
		"Choose which 3DS display shows the interface.",
		"Hide the unused display while playing.",
		"Choose the appearance of the whole interface.",
		"Check buttons, Circle Pad and touchscreen.",
		"Store your preferences on the SD card.",
		"Save preferences and close Sys-PadLink."
	};
	const padlink_palette_t *palette = padlink_theme_get(settings->theme);
	u16 width = menu_logical_width(screen);
	int card_width = (width - 32) / 3;

	draw_menu_header(settings, screen, "SYS-PADLINK / CONTROLLER LINK");
	draw_theme_text(settings, screen, 13, 43, "3DS CONTROLLER");
	draw_theme_text(settings, screen, 13, 58, "Use your 3DS as a Switch controller.");

	drawBoxScreen(screen, 10, 83, width - 20, 55,
		palette->selection.r, palette->selection.g, palette->selection.b);
	drawBoxScreen(screen, 10, 83, 4, 55,
		palette->accent.r, palette->accent.g, palette->accent.b);
	draw_menu_row_text(settings, screen, true, 20, 94,
		"SELECTED  /  %s", item_names[selected]);
	draw_theme_text(settings, screen, 20, 113, "%s",
		item_descriptions[selected]);

	drawBoxScreen(screen, 10, 150, width - 20, 62,
		palette->background.r, palette->background.g, palette->background.b);
	drawBoxScreen(screen, 10 + card_width + 6, 158, 1, 45,
		palette->border.r, palette->border.g, palette->border.b);
	drawBoxScreen(screen, 10 + (card_width + 6) * 2, 158, 1, 45,
		palette->border.r, palette->border.g, palette->border.b);
	draw_theme_text(settings, screen, 17, 160, "PROFILE");
	draw_menu_row_text(settings, screen, true, 17, 180, "%s",
		profile_names[settings->profile]);
	draw_theme_text(settings, screen, 17 + card_width + 6, 160, "RIGHT STICK");
	draw_menu_row_text(settings, screen, true, 17 + card_width + 6, 180,
		"%s", settings->touchscreen_right_stick ? "TOUCH ON" : "OFF");
	draw_theme_text(settings, screen, 17 + (card_width + 6) * 2, 160, "THEME");
	draw_menu_row_text(settings, screen, true, 17 + (card_width + 6) * 2, 180,
		"%s", padlink_theme_name(settings->theme));
	draw_theme_text(settings, screen, 13, 220, "NAVIGATE ON THE LOWER SCREEN");
}

static void draw_main_menu_on_screen(const padlink_settings_t *settings,
	int selected, gfxScreen_t screen)
{
	char line[72];
	static const char *menu_labels[10] =
	{
		"START PADLINK", "PROFILE", "BUTTON MAPPING",
		"TOUCH RIGHT STICK", "MENU SCREEN", "BLACKOUT UNUSED",
		"THEME", "INPUT TEST", "SAVE SETTINGS", "EXIT"
	};
	u16 width = menu_logical_width(screen);
	const int first_y = 35;
	const int row_height = 16;
	const padlink_palette_t *palette = padlink_theme_get(settings->theme);
	int i;

	if (settings->menu_display == PADLINK_MENU_DISPLAY_BOTH
		&& screen == GFX_TOP)
	{
		draw_main_overview_on_screen(settings, selected, screen);
		return ;
	}
	draw_menu_header(settings, screen, "CONTROL CENTER");
	for (i = 0; i < 10; i++)
	{
		int y = first_y + i * row_height;

		if (i == selected)
		{
			drawBoxScreen(screen, 7, y - 2, width - 14, 14,
				palette->selection.r, palette->selection.g, palette->selection.b);
			drawBoxScreen(screen, 7, y - 2, 3, 14,
				palette->accent.r, palette->accent.g, palette->accent.b);
		}
		switch (i)
		{
			case 1:
				snprintf(line, sizeof(line), "%02d  %-18s %s%s",
					i + 1, menu_labels[i], profile_names[settings->profile],
					settings->custom_mapping ? " *" : "");
				break ;
			case 3:
				snprintf(line, sizeof(line), "%02d  %-18s %s",
					i + 1, menu_labels[i],
					settings->touchscreen_right_stick ? "ON" : "OFF");
				break ;
			case 4:
				snprintf(line, sizeof(line), "%02d  %-18s %s",
					i + 1, menu_labels[i], display_names[settings->menu_display]);
				break ;
			case 5:
				snprintf(line, sizeof(line), "%02d  %-18s %s",
					i + 1, menu_labels[i], settings->blackout_unused ? "ON" : "OFF");
				break ;
			case 6:
				snprintf(line, sizeof(line), "%02d  %-18s %s",
					i + 1, menu_labels[i], padlink_theme_name(settings->theme));
				break ;
			default:
				snprintf(line, sizeof(line), "%02d  %s", i + 1, menu_labels[i]);
				break ;
		}
		draw_menu_row_text(settings, screen, i == selected, 14, y, "%s", line);
	}
	draw_theme_text(settings, screen, 9, 204, "UP/DOWN  SELECT");
	draw_theme_text(settings, screen, 9, 216, "A  CONFIRM     B  BACK");
}

static void draw_mapping_menu_on_screen(const padlink_settings_t *settings,
	int selected, gfxScreen_t screen)
{
	static const char *target_short_names[PADLINK_BUTTON_TARGET_COUNT] =
	{
		"A", "B", "X", "Y", "L", "R", "ZL", "ZR",
		"PLUS", "MINUS", "DP UP", "DP DOWN", "DP LEFT", "DP RIGHT"
	};
	int i;
	u16 width = menu_logical_width(screen);
	int card_width = (width - 24) / 2;
	const padlink_palette_t *palette = padlink_theme_get(settings->theme);

	draw_menu_header(settings, screen, "BUTTON MAPPING");
	for (i = 0; i < PADLINK_BUTTON_TARGET_COUNT; i++)
	{
		int column = i / 7;
		int row = i % 7;
		int x = 8 + column * (card_width + 8);
		int y = 35 + row * 23;
		bool active = (i == selected);

		drawBoxScreen(screen, x, y, card_width, 20,
			active ? palette->selection.r : palette->background.r,
			active ? palette->selection.g : palette->background.g,
			active ? palette->selection.b : palette->background.b);
		if (active)
			drawBoxScreen(screen, x, y, 3, 20,
				palette->accent.r, palette->accent.g, palette->accent.b);
		draw_menu_row_text(settings, screen, active, x + 6, y + 6,
			"%s", target_short_names[i]);
		drawBoxScreen(screen, x + card_width - 54, y + 3, 49, 14,
			palette->header.r, palette->header.g, palette->header.b);
		draw_menu_row_text(settings, screen, true, x + card_width - 50, y + 6,
			"%s", source_names[settings->button_map[i]]);
	}
	draw_theme_text(settings, screen, 8, 207, "UP/DOWN: TARGET");
	draw_theme_text(settings, screen, 8, 219, "LEFT/RIGHT: CHANGE   B: BACK");
}

static void draw_input_test_on_screen(const padlink_settings_t *settings,
	gfxScreen_t screen)
{
	circlePosition circle;
	touchPosition touch;
	u32 keys;
	u16 width = menu_logical_width(screen);
	int card_width = (width - 24) / 2;
	int right_x = 16 + card_width;
	const padlink_palette_t *palette = padlink_theme_get(settings->theme);
	int card_y[4] = { 36, 36, 112, 112 };
	int card_x[4] = { 8, 0, 8, 0 };
	int i;

	hidCircleRead(&circle);
	hidTouchRead(&touch);
	keys = hidKeysHeld();
	card_x[1] = right_x;
	card_x[3] = right_x;
	draw_menu_header(settings, screen, "LIVE INPUT TEST");

	for (i = 0; i < 4; i++)
	{
		drawBoxScreen(screen, card_x[i], card_y[i], card_width, 66,
			palette->background.r, palette->background.g, palette->background.b);
		drawBoxScreen(screen, card_x[i], card_y[i], card_width, 2,
			palette->accent.r, palette->accent.g, palette->accent.b);
	}
	draw_theme_text(settings, screen, 14, 43, "FACE BUTTONS");
	draw_theme_text(settings, screen, right_x + 6, 43, "SHOULDERS");
	draw_theme_text(settings, screen, 14, 119, "CIRCLE PAD");
	draw_theme_text(settings, screen, right_x + 6, 119, "TOUCHSCREEN");

	draw_menu_row_text(settings, screen, (keys & KEY_A) != 0, 14, 61,
		"A:%s  B:%s", (keys & KEY_A) ? "ON" : "--",
		(keys & KEY_B) ? "ON" : "--");
	draw_menu_row_text(settings, screen, (keys & KEY_X) != 0, 14, 77,
		"X:%s  Y:%s", (keys & KEY_X) ? "ON" : "--",
		(keys & KEY_Y) ? "ON" : "--");
	draw_theme_text(settings, screen, right_x + 6, 61,
		"L:%s  R:%s", (keys & KEY_L) ? "ON" : "--",
		(keys & KEY_R) ? "ON" : "--");
	draw_theme_text(settings, screen, right_x + 6, 77,
		"START:%s SELECT:%s", (keys & KEY_START) ? "ON" : "--",
		(keys & KEY_SELECT) ? "ON" : "--");

	draw_theme_text(settings, screen, 14, 137, "X:%d  Y:%d",
		circle.dx, circle.dy);
	draw_theme_text(settings, screen, 14, 153, "MOVE TO TEST");
	if (keys & KEY_TOUCH)
	{
		draw_menu_row_text(settings, screen, true, right_x + 6, 137, "TOUCH: ON");
		draw_theme_text(settings, screen, right_x + 6, 153,
			"X:%u  Y:%u", touch.px, touch.py);
	}
	else
	{
		draw_theme_text(settings, screen, right_x + 6, 137, "TOUCH: RELEASED");
		draw_theme_text(settings, screen, right_x + 6, 153, "PRESS THE SCREEN");
	}
	draw_theme_text(settings, screen, 9, 207, "PRESS EACH CONTROL TO TEST");
	draw_theme_text(settings, screen, 9, 219, "B: BACK TO CONTROL CENTER");
}

static void draw_menu_frame(const padlink_settings_t *settings,
	int selected, bool editing_mapping, int mapping_selected,
	bool input_test)
{
	gfxScreen_t screens[2] = { GFX_TOP, GFX_BOTTOM };
	int i;

	for (i = 0; i < 2; i++)
	{
		if (!screen_is_selected(settings, screens[i]))
			continue ;
		if (input_test)
			draw_input_test_on_screen(settings, screens[i]);
		else if (editing_mapping)
			draw_mapping_menu_on_screen(settings, mapping_selected, screens[i]);
		else
			draw_main_menu_on_screen(settings, selected, screens[i]);
	}
	draw_inactive_screen(settings);
}

bool padlink_menu_run(padlink_settings_t *settings)
{
	int selected = 0;
	int mapping_selected = 0;
	bool editing_mapping = false;
	bool input_test = false;
	u32 keys;
	u32 frame_counter = 0;

	if (settings == NULL)
		return false;
	while (aptMainLoop())
	{
		bool redraw;

		redraw = (frame_counter == 0);
		hidScanInput();
		keys = hidKeysDown();
		if (keys != 0)
			redraw = true;
		if (input_test && (frame_counter % 4) == 0)
			redraw = true;
		if (input_test)
		{
			if (keys & KEY_B)
				input_test = false;
		}
		else if (editing_mapping)
		{
			if (keys & KEY_DUP)
				mapping_selected = (mapping_selected + PADLINK_BUTTON_TARGET_COUNT - 1) % PADLINK_BUTTON_TARGET_COUNT;
			if (keys & KEY_DDOWN)
				mapping_selected = (mapping_selected + 1) % PADLINK_BUTTON_TARGET_COUNT;
			if (keys & KEY_DLEFT)
			{
				settings->button_map[mapping_selected] =
					(settings->button_map[mapping_selected] + PADLINK_BUTTON_SOURCE_COUNT - 1)
					% PADLINK_BUTTON_SOURCE_COUNT;
				settings->custom_mapping = 1;
			}
			if ((keys & KEY_DRIGHT) || (keys & KEY_A))
			{
				settings->button_map[mapping_selected] =
					(settings->button_map[mapping_selected] + 1)
					% PADLINK_BUTTON_SOURCE_COUNT;
				settings->custom_mapping = 1;
			}
			if (keys & KEY_B)
				editing_mapping = false;
		}
		else
		{
			if (keys & KEY_DUP)
				selected = (selected + 9) % 10;
			if (keys & KEY_DDOWN)
				selected = (selected + 1) % 10;
			if (selected == 1 && (keys & KEY_DLEFT))
				apply_profile(settings, (settings->profile + 2) % 3);
			if (selected == 1 && (keys & KEY_DRIGHT))
				apply_profile(settings, (settings->profile + 1) % 3);
			if (selected == 4 && (keys & KEY_DLEFT))
				settings->menu_display = (settings->menu_display + 2) % 3;
			if (selected == 4 && (keys & KEY_DRIGHT))
				settings->menu_display = (settings->menu_display + 1) % 3;
			if (selected == 6 && (keys & KEY_DLEFT))
				settings->theme = (settings->theme + PADLINK_THEME_COUNT - 1)
					% PADLINK_THEME_COUNT;
			if (selected == 6 && (keys & KEY_DRIGHT))
				settings->theme = (settings->theme + 1) % PADLINK_THEME_COUNT;
			if (keys & KEY_A)
			{
				if (selected == 0)
				{
					padlink_settings_save(settings);
					return true;
				}
				if (selected == 1)
					apply_profile(settings, (settings->profile + 1) % 3);
				else if (selected == 2)
				{
					editing_mapping = true;
					mapping_selected = 0;
				}
				else if (selected == 3)
					settings->touchscreen_right_stick =
						!settings->touchscreen_right_stick;
				else if (selected == 4)
					settings->menu_display = (settings->menu_display + 1) % 3;
				else if (selected == 5)
					settings->blackout_unused = !settings->blackout_unused;
				else if (selected == 6)
					settings->theme = (settings->theme + 1) % PADLINK_THEME_COUNT;
				else if (selected == 7)
					input_test = true;
				else if (selected == 8)
					padlink_settings_save(settings);
				else if (selected == 9)
				{
					padlink_settings_save(settings);
					return false;
				}
			}
		}
		/*
		 * The setup menu is static most of the time. Only repaint after input;
		 * the live input test refreshes at 15 Hz rather than redrawing both
		 * full framebuffers on every VBlank.
		 */
		if (redraw)
		{
			draw_menu_frame(settings, selected, editing_mapping,
				mapping_selected, input_test);
			gfxFlushBuffers();
			gfxSwapBuffers();
		}
		gspWaitForVBlank();
		frame_counter++;
	}
	return false;
}
