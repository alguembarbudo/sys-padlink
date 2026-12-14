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

static void draw_menu_header(const padlink_settings_t *settings,
	gfxScreen_t screen, const char *title)
{
	const padlink_palette_t *palette = padlink_theme_get(settings->theme);
	u16 height = 0;

	gfxGetFramebuffer(screen, GFX_LEFT, NULL, &height);

	/*
	 * The panel is the dominant surface. Clear once to the panel color and
	 * draw only the narrow outer frame; avoid repainting two overlapping
	 * near-full-screen rectangles every VBlank.
	 */
	clearScreenColorOn(screen, palette->panel.r,
		palette->panel.g, palette->panel.b);
	drawBoxScreen(screen, 0, 0, height, 4,
		palette->background.r, palette->background.g, palette->background.b);
	drawBoxScreen(screen, 0, 236, height, 4,
		palette->background.r, palette->background.g, palette->background.b);
	drawBoxScreen(screen, 0, 4, 4, 232,
		palette->background.r, palette->background.g, palette->background.b);
	drawBoxScreen(screen, height - 4, 4, 4, 232,
		palette->background.r, palette->background.g, palette->background.b);
	drawBoxScreen(screen, 4, 4, height - 8, 1,
		palette->border.r, palette->border.g, palette->border.b);
	drawBoxScreen(screen, 4, 235, height - 8, 1,
		palette->border.r, palette->border.g, palette->border.b);
	drawBoxScreen(screen, 4, 5, 1, 230,
		palette->border.r, palette->border.g, palette->border.b);
	drawBoxScreen(screen, height - 5, 5, 1, 230,
		palette->border.r, palette->border.g, palette->border.b);
	drawBoxScreen(screen, 5, 5, height - 10, 23,
		palette->header.r, palette->header.g, palette->header.b);
	draw_menu_row_text(settings, screen, true, 12, 12, "%s", title);
}

static void draw_main_menu_on_screen(const padlink_settings_t *settings,
	int selected, gfxScreen_t screen)
{
	char line[72];
	u16 screen_width = 0;
	int i;
	const int first_y = 34;
	const int row_height = 17;
	const padlink_palette_t *palette = padlink_theme_get(settings->theme);

	/* libctru's framebuffer height is the logical width after rotation. */
	gfxGetFramebuffer(screen, GFX_LEFT, NULL, &screen_width);
	draw_menu_header(settings, screen, "SYS-PADLINK / PRO CONTROLLER");
	for (i = 0; i < 10; i++)
	{
		int y = first_y + i * row_height;
		if (i == selected)
		{
			drawBoxScreen(screen, 6, y - 2, screen_width - 12, 15,
				palette->selection.r, palette->selection.g, palette->selection.b);
			drawBoxScreen(screen, 6, y - 2, 3, 15,
				palette->accent.r, palette->accent.g, palette->accent.b);
		}
		switch (i)
		{
			case 0:
				draw_menu_row_text(settings, screen, i == selected, 14, y, "START PADLINK");
				break ;
			case 1:
				snprintf(line, sizeof(line), "PROFILE: %s%s",
					profile_names[settings->profile],
					settings->custom_mapping ? " *" : "");
				draw_menu_row_text(settings, screen, i == selected, 14, y, "%s", line);
				break ;
			case 2:
				draw_menu_row_text(settings, screen, i == selected, 14, y, "BUTTON MAPPING");
				break ;
			case 3:
				draw_menu_row_text(settings, screen, i == selected, 14, y, "TOUCH RIGHT STICK: %s",
					settings->touchscreen_right_stick ? "ON" : "OFF");
				break ;
			case 4:
				draw_menu_row_text(settings, screen, i == selected, 14, y, "MENU SCREEN: %s",
					display_names[settings->menu_display]);
				break ;
			case 5:
				draw_menu_row_text(settings, screen, i == selected, 14, y, "BLACKOUT UNUSED: %s",
					settings->blackout_unused ? "ON" : "OFF");
				break ;
			case 6:
				snprintf(line, sizeof(line), "THEME: %s", padlink_theme_name(settings->theme));
				draw_menu_row_text(settings, screen, i == selected, 14, y, "%s", line);
				break ;
			case 7:
				draw_menu_row_text(settings, screen, i == selected, 14, y, "INPUT TEST");
				break ;
			case 8:
				draw_menu_row_text(settings, screen, i == selected, 14, y, "SAVE SETTINGS");
				break ;
			default:
				draw_menu_row_text(settings, screen, i == selected, 14, y, "EXIT");
				break ;
		}
	}
	draw_theme_text(settings, screen, 8, 202, "UP/DOWN: SELECT   A: CONFIRM");
	draw_theme_text(settings, screen, 8, 214, "LEFT/RIGHT: CHANGE VALUE");
	draw_theme_text(settings, screen, 8, 226, "PADLINK CFG: SD CARD");
}

static void draw_mapping_menu_on_screen(const padlink_settings_t *settings,
	int selected, gfxScreen_t screen)
{
	char line[64];
	int i;
	u16 screen_width = 0;
	const padlink_palette_t *palette = padlink_theme_get(settings->theme);

	gfxGetFramebuffer(screen, GFX_LEFT, NULL, &screen_width);
	draw_menu_header(settings, screen, "BUTTON MAPPING / PRO CONTROLLER");
	for (i = 0; i < PADLINK_BUTTON_TARGET_COUNT; i++)
	{
		int y = 31 + i * 11;
		if (i == selected)
		{
			drawBoxScreen(screen, 4, y - 1, screen_width - 8, 10,
				palette->selection.r, palette->selection.g, palette->selection.b);
			drawBoxScreen(screen, 4, y - 1, 3, 10,
				palette->accent.r, palette->accent.g, palette->accent.b);
		}
		snprintf(line, sizeof(line), "%-10s <- %s", target_names[i],
			source_names[settings->button_map[i]]);
		draw_menu_row_text(settings, screen, i == selected, 8, y, "%s", line);
	}
	draw_theme_text(settings, screen, 8, 207, "UP/DOWN: TARGET  LEFT/RIGHT: SOURCE");
	draw_theme_text(settings, screen, 8, 220, "A: NEXT SOURCE   B: BACK");
}

static void draw_input_test_on_screen(const padlink_settings_t *settings, gfxScreen_t screen)
{
	circlePosition circle;
	touchPosition touch;
	u32 keys;
	char line[72];

	hidCircleRead(&circle);
	hidTouchRead(&touch);
	keys = hidKeysHeld();
	draw_menu_header(settings, screen, "LIVE INPUT TEST");
	snprintf(line, sizeof(line), "FACE A:%s B:%s X:%s Y:%s",
		(keys & KEY_A) ? "ON" : "--", (keys & KEY_B) ? "ON" : "--",
		(keys & KEY_X) ? "ON" : "--", (keys & KEY_Y) ? "ON" : "--");
	draw_theme_text(settings, screen, 12, 43, "%s", line);
	snprintf(line, sizeof(line), "SHOULDERS L:%s R:%s",
		(keys & KEY_L) ? "ON" : "--", (keys & KEY_R) ? "ON" : "--");
	draw_theme_text(settings, screen, 12, 62, "%s", line);
	snprintf(line, sizeof(line), "SYSTEM START:%s SELECT:%s",
		(keys & KEY_START) ? "ON" : "--", (keys & KEY_SELECT) ? "ON" : "--");
	draw_theme_text(settings, screen, 12, 81, "%s", line);
	snprintf(line, sizeof(line), "DPAD U:%s D:%s L:%s R:%s",
		(keys & KEY_DUP) ? "ON" : "--", (keys & KEY_DDOWN) ? "ON" : "--",
		(keys & KEY_DLEFT) ? "ON" : "--", (keys & KEY_DRIGHT) ? "ON" : "--");
	draw_theme_text(settings, screen, 12, 100, "%s", line);
	snprintf(line, sizeof(line), "CIRCLE PAD: X=%d Y=%d", circle.dx, circle.dy);
	draw_theme_text(settings, screen, 12, 125, "%s", line);
	if (keys & KEY_TOUCH)
		snprintf(line, sizeof(line), "TOUCH: X=%u Y=%u", touch.px, touch.py);
	else
		snprintf(line, sizeof(line), "TOUCH: RELEASED");
	draw_theme_text(settings, screen, 12, 150, "%s", line);
	draw_theme_text(settings, screen, 12, 207, "Press each control to verify input.");
	draw_theme_text(settings, screen, 12, 222, "B: BACK TO MENU");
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
