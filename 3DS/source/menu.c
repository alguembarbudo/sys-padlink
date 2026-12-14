#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#include <3ds.h>
#include "drawing.h"
#include "buttons.h"
#include "settings.h"

#define SETTINGS_PATH "sdmc:/3ds/padlink.cfg"

static const char *profile_names[] =
{
	"STANDARD PRO",
	"A / B SWAP",
	"X / Y SWAP"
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
	apply_profile(settings, 0);
}

void padlink_settings_load(padlink_settings_t *settings)
{
	FILE *file;
	char line[160];
	char *value;
	char *token;
	unsigned int profile;
	unsigned int touch;
	unsigned int index;
	unsigned long parsed;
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
			if (sscanf(line + 8, "%u", &profile) == 1 && profile < 3)
				settings->profile = (u8)profile;
		}
		else if (strncmp(line, "touchscreen_right_stick=", 24) == 0)
		{
			if (sscanf(line + 24, "%u", &touch) == 1)
				settings->touchscreen_right_stick = touch ? 1 : 0;
		}
		else if (strncmp(line, "custom_mapping=", 15) == 0)
		{
			if (sscanf(line + 15, "%u", &touch) == 1)
				settings->custom_mapping = touch ? 1 : 0;
		}
		else if (strncmp(line, "map=", 4) == 0)
		{
			value = line + 4;
			index = 0;
			token = strtok(value, ",\r\n");
			while (token != NULL && index < PADLINK_BUTTON_TARGET_COUNT)
			{
				parsed = strtoul(token, NULL, 10);
				if (parsed >= PADLINK_BUTTON_SOURCE_COUNT)
					break ;
				settings->button_map[index++] = (u8)parsed;
				token = strtok(NULL, ",\r\n");
			}
			if (index != PADLINK_BUTTON_TARGET_COUNT)
				padlink_settings_defaults(settings);
			else
				map_loaded = true;
		}
	}
	fclose(file);
	if (!map_loaded)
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
	fprintf(file, "map=");
	for (i = 0; i < PADLINK_BUTTON_TARGET_COUNT; i++)
		fprintf(file, "%s%u", i == 0 ? "" : ",",
			(unsigned int)settings->button_map[i]);
	fprintf(file, "\n");
	fclose(file);
}

static void draw_menu_header(const char *title)
{
	u8 *top_frame;

	clearScreen();
	drawBox(4, 4, 312, 22, 28, 52, 92);
	drawString(12, 10, "%s", title);

	// Use the top 400x240 display for context and setup hints while
	// keeping the selectable menu on the touchscreen.
	top_frame = gfxGetFramebuffer(GFX_TOP, GFX_LEFT, NULL, NULL);
	if (top_frame != NULL)
	{
		memset(top_frame, 0, 400 * 240 * 3);
		drawBoxFramebuffer(top_frame, 8, 8, 384, 30, 28, 52, 92);
		drawStringFramebuffer(top_frame, 18, 18,
			"SYS-PADLINK  /  NINTENDO SWITCH PRO CONTROLLER");
		drawStringFramebuffer(top_frame, 18, 66, (char *)title);
		drawStringFramebuffer(top_frame, 18, 106,
			"Circle Pad: left analog stick");
		drawStringFramebuffer(top_frame, 18, 126,
			"Bottom touchscreen: optional right analog stick");
		drawStringFramebuffer(top_frame, 18, 166,
			"Use the 3DS D-Pad and A/B buttons to configure.");
		drawStringFramebuffer(top_frame, 18, 190,
			"Settings are saved to the SD card.");
	}
}

static void draw_main_menu(const padlink_settings_t *settings, int selected)
{
	char line[64];
	const int first_y = 42;
	const int row_height = 22;
	int i;

	draw_menu_header("SYS-PADLINK  /  PRO CONTROLLER");
	for (i = 0; i < 6; i++)
	{
		int y = first_y + i * row_height;
		if (i == selected)
			drawBox(7, y - 3, 306, 17, 48, 76, 116);
		switch (i)
		{
			case 0:
				drawString(16, y, "START PADLINK");
				break ;
			case 1:
				snprintf(line, sizeof(line), "PROFILE: %s%s",
					profile_names[settings->profile],
					settings->custom_mapping ? " *" : "");
				drawString(16, y, "%s", line);
				break ;
			case 2:
				drawString(16, y, "BUTTON MAPPING");
				break ;
			case 3:
				drawString(16, y, "TOUCH RIGHT STICK: %s",
					settings->touchscreen_right_stick ? "ON" : "OFF");
				break ;
			case 4:
				drawString(16, y, "SAVE SETTINGS");
				break ;
			default:
				drawString(16, y, "EXIT");
				break ;
		}
	}
	drawString(8, 190, "UP/DOWN: SELECT   A: CONFIRM");
	drawString(8, 204, "LEFT/RIGHT: CHANGE PROFILE");
	drawString(8, 220, "Settings: 3ds/padlink.cfg");
}

static void draw_mapping_menu(const padlink_settings_t *settings, int selected)
{
	char line[64];
	int i;

	draw_menu_header("BUTTON MAPPING  /  PRO CONTROLLER");
	for (i = 0; i < PADLINK_BUTTON_TARGET_COUNT; i++)
	{
		int y = 34 + i * 12;
		if (i == selected)
			drawBox(4, y - 2, 312, 11, 48, 76, 116);
		snprintf(line, sizeof(line), "%-10s <- %s", target_names[i],
			source_names[settings->button_map[i]]);
		drawString(8, y, "%s", line);
	}
	drawString(8, 210, "UP/DOWN: TARGET  LEFT/RIGHT: SOURCE");
	drawString(8, 224, "B: BACK   A: NEXT SOURCE");
}

bool padlink_menu_run(padlink_settings_t *settings)
{
	int selected = 0;
	int mapping_selected = 0;
	bool editing_mapping = false;
	u32 keys;

	if (settings == NULL)
		return false;
	while (aptMainLoop())
	{
		hidScanInput();
		keys = hidKeysDown();
		if (editing_mapping)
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
			draw_mapping_menu(settings, mapping_selected);
		}
		else
		{
			if (keys & KEY_DUP)
				selected = (selected + 5) % 6;
			if (keys & KEY_DDOWN)
				selected = (selected + 1) % 6;
			if (selected == 1 && (keys & KEY_DLEFT))
			{
				u8 profile = (settings->profile + 2) % 3;
				apply_profile(settings, profile);
			}
			if (selected == 1 && (keys & KEY_DRIGHT))
			{
				u8 profile = (settings->profile + 1) % 3;
				apply_profile(settings, profile);
			}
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
					padlink_settings_save(settings);
				else if (selected == 5)
				{
					padlink_settings_save(settings);
					return false;
				}
			}
			draw_main_menu(settings, selected);
		}
		gfxFlushBuffers();
		gspWaitForVBlank();
		gfxSwapBuffers();
	}
	return false;
}
