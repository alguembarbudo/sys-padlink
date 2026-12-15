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
#define MENU_ITEM_COUNT 13
#define CARD_Y 61
#define CARD_STEP 27
#define CARD_HEIGHT 24
#define CARD_WIDTH 150

static const char *profile_names[] =
{
	"PADRÃO", "TROCA A/B", "TROCA X/Y"
};

/* Keep stored IDs 0..5 stable for existing padlink.cfg files. */
static const char *skin_names[PADLINK_CONTROLLER_SKIN_COUNT] =
{
	"SWITCH PRO", "JOY-CON", "DUALSENSE", "XBOX", "STEAM", "RETRO",
	"JOY-CON ESQ.", "JOY-CON DIR."
};

static const u8 skin_cycle_order[PADLINK_CONTROLLER_SKIN_COUNT] =
	{ 0, 1, 6, 7, 2, 3, 4, 5 };

static u8 cycle_controller_skin(u8 current, int direction)
{
	int index = 0;
	int i;

	for (i = 0; i < PADLINK_CONTROLLER_SKIN_COUNT; i++)
	{
		if (skin_cycle_order[i] == current)
		{
			index = i;
			break;
		}
	}
	if (direction < 0)
		index = (index + PADLINK_CONTROLLER_SKIN_COUNT - 1)
			% PADLINK_CONTROLLER_SKIN_COUNT;
	else
		index = (index + 1) % PADLINK_CONTROLLER_SKIN_COUNT;
	return skin_cycle_order[index];
}

static const char *display_names[] = { "AMBAS", "SUPERIOR", "INFERIOR" };
static const char *touch_mode_names[] =
{
	"DESLIGADO", "TOQUE", "PAD VIRTUAL", "C-STICK 3DS"
};

static const char *touch_mode_name(u8 mode)
{
	if (mode > PADLINK_TOUCH_MODE_CSTICK)
		mode = PADLINK_TOUCH_MODE_RIGHT_STICK;
	return touch_mode_names[mode];
}

static const char *target_names[PADLINK_BUTTON_TARGET_COUNT] =
{
	"A", "B", "X", "Y", "L", "R", "ZL", "ZR",
	"MAIS", "MENOS", "CIMA", "BAIXO", "ESQ", "DIR"
};

static const char *source_names[PADLINK_BUTTON_SOURCE_COUNT] =
{
	"NENHUM", "A", "B", "X", "Y", "L", "R", "SELECT", "START",
	"CIMA", "BAIXO", "ESQ", "DIR"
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
	settings->touchscreen_right_stick = PADLINK_TOUCH_MODE_RIGHT_STICK;
	settings->analog_deadzone = 8;
	settings->analog_sensitivity = 100;
	settings->menu_display = PADLINK_MENU_DISPLAY_BOTH;
	settings->blackout_unused = 0;
	settings->theme = PADLINK_THEME_NINTENDO;
	settings->controller_skin = 0;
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
			if (sscanf(line + 24, "%u", &parsed_value) == 1
				&& parsed_value <= PADLINK_TOUCH_MODE_CSTICK)
				settings->touchscreen_right_stick = (u8)parsed_value;
		}
		else if (strncmp(line, "analog_deadzone=", 16) == 0)
		{
			if (sscanf(line + 16, "%u", &parsed_value) == 1
				&& parsed_value <= PADLINK_STICK_DEADZONE_MAX)
				settings->analog_deadzone = (u8)parsed_value;
		}
		else if (strncmp(line, "analog_sensitivity=", 19) == 0)
		{
			if (sscanf(line + 19, "%u", &parsed_value) == 1
				&& parsed_value >= PADLINK_STICK_SENSITIVITY_MIN
				&& parsed_value <= PADLINK_STICK_SENSITIVITY_MAX)
				settings->analog_sensitivity = (u8)parsed_value;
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
		else if (strncmp(line, "controller_skin=", 16) == 0)
		{
			if (sscanf(line + 16, "%u", &parsed_value) == 1
				&& parsed_value < PADLINK_CONTROLLER_SKIN_COUNT)
				settings->controller_skin = (u8)parsed_value;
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
	fprintf(file, "analog_deadzone=%u\n", (unsigned int)settings->analog_deadzone);
	fprintf(file, "analog_sensitivity=%u\n", (unsigned int)settings->analog_sensitivity);
	fprintf(file, "custom_mapping=%u\n", (unsigned int)settings->custom_mapping);
	fprintf(file, "menu_display=%u\n", (unsigned int)settings->menu_display);
	fprintf(file, "blackout_unused=%u\n", (unsigned int)settings->blackout_unused);
	fprintf(file, "theme=%u\n", (unsigned int)settings->theme);
	fprintf(file, "controller_skin=%u\n", (unsigned int)settings->controller_skin);
	fprintf(file, "map=");
	for (i = 0; i < PADLINK_BUTTON_TARGET_COUNT; i++)
		fprintf(file, "%s%u", i == 0 ? "" : ",",
			(unsigned int)settings->button_map[i]);
	fprintf(file, "\n");
	fclose(file);
}


static void draw_text_color(gfxScreen_t screen, int x, int y,
	const padlink_color_t *color, const padlink_palette_t *palette,
	const char *format, ...)
{
	char line[192];
	va_list args;

	va_start(args, format);
	vsnprintf(line, sizeof(line), format, args);
	va_end(args);
	drawStringScreenColor(screen, x, y, color->r, color->g, color->b,
		palette->shadow.r, palette->shadow.g, palette->shadow.b,
		"%s", line);
}

static void draw_text_color_fit(gfxScreen_t screen, int x, int y,
	int max_width, const padlink_color_t *color,
	const padlink_palette_t *palette, const char *format, ...)
{
	char line[192];
	va_list args;

	va_start(args, format);
	vsnprintf(line, sizeof(line), format, args);
	va_end(args);
	drawStringScreenColorLimited(screen, x, y, max_width,
		color->r, color->g, color->b,
		palette->shadow.r, palette->shadow.g, palette->shadow.b,
		"%s", line);
}

static void draw_text(const padlink_settings_t *settings,
	gfxScreen_t screen, int x, int y, const char *format, ...)
{
	const padlink_palette_t *palette = padlink_theme_get(settings->theme);
	char line[192];
	va_list args;

	va_start(args, format);
	vsnprintf(line, sizeof(line), format, args);
	va_end(args);
	draw_text_color(screen, x, y, &palette->text, palette, "%s", line);
}

static void clear_theme_screen(const padlink_settings_t *settings,
	gfxScreen_t screen)
{
	const padlink_palette_t *palette = padlink_theme_get(settings->theme);

	clearScreenColorOn(screen, palette->background.r,
		palette->background.g, palette->background.b);
}

static void draw_panel(const padlink_settings_t *settings, gfxScreen_t screen,
	int x, int y, int width, int height, const char *title)
{
	const padlink_palette_t *palette = padlink_theme_get(settings->theme);

	drawBoxScreen(screen, x, y, width, height,
		palette->border.r, palette->border.g, palette->border.b);
	drawBoxScreen(screen, x + 1, y + 1, width - 2, height - 2,
		palette->panel.r, palette->panel.g, palette->panel.b);
	drawBoxScreen(screen, x + 1, y + 1, width - 2, 20,
		palette->header.r, palette->header.g, palette->header.b);
	draw_text_color_fit(screen, x + 8, y + 7, width - 16,
		&palette->text, palette, "%s", title);
}

static void draw_dashboard(const padlink_settings_t *settings,
	gfxScreen_t screen)
{
	const padlink_palette_t *palette = padlink_theme_get(settings->theme);

	clear_theme_screen(settings, screen);
	drawBoxScreen(screen, 0, 0, 400, 4,
		palette->accent.r, palette->accent.g, palette->accent.b);
	draw_text(settings, screen, 10, 9, "SYS-PADLINK");
	draw_text_color(screen, 116, 9, &palette->muted, palette,
		"3DS  <->  CONTROLE SWITCH");
	draw_text_color(screen, 337, 9, &palette->positive, palette, "PRONTO");

	draw_panel(settings, screen, 8, 31, 236, 177, "CONTROLE ATIVO");
	drawControllerScreen(screen, 46, 55, settings->controller_skin,
		settings->profile);
	draw_text_color_fit(screen, 18, 173, 210, &palette->muted, palette,
		"MODELO: %s", skin_names[settings->controller_skin]);
	draw_text_color_fit(screen, 18, 187, 210, &palette->muted, palette,
		"PERFIL: %s", profile_names[settings->profile]);
	draw_text_color_fit(screen, 18, 200, 210, &palette->muted, palette,
		"BOTÕES: %s", settings->custom_mapping ? "PERSONAL." : "PADRÃO");

	draw_panel(settings, screen, 250, 31, 142, 177, "CONEXÃO");
	draw_text_color(screen, 264, 65, &palette->positive, palette,
		"NÃO INICIADA");
	draw_text_color(screen, 264, 83, &palette->muted, palette,
		"PRONTA");
	drawBoxScreen(screen, 263, 105, 116, 1,
		palette->border.r, palette->border.g, palette->border.b);
	draw_text(settings, screen, 264, 118, "PAD VIRTUAL");
	draw_text_color(screen, 264, 135, &palette->muted, palette,
		"SWITCH PRO");
	draw_text(settings, screen, 264, 158, "ENTRADA DIR.");
	draw_text_color(screen, 264, 175, &palette->muted, palette,
		"%s", touch_mode_name(settings->touchscreen_right_stick));
	draw_text_color(screen, 264, 192, &palette->muted, palette,
		"UDP: 6000");
	draw_text_color(screen, 10, 222, &palette->muted, palette,
		"START + SELECT: SAIR");
}

static void draw_card(const padlink_settings_t *settings, int index,
	int selected, const char *label, const char *value)
{
	const padlink_palette_t *palette = padlink_theme_get(settings->theme);
	int col = (index - 1) & 1;
	int row = (index - 1) / 2;
	int x = col == 0 ? 8 : 162;
	int y = CARD_Y + row * CARD_STEP;
	bool active = (index == selected);
	static const char *icons[] =
		{ "P", "C", "M", "E", "T", "O", "T", "I", "S", "Z", "S", "X" };

	drawBoxScreen(GFX_BOTTOM, x, y, CARD_WIDTH, CARD_HEIGHT,
		active ? palette->accent.r : palette->border.r,
		active ? palette->accent.g : palette->border.g,
		active ? palette->accent.b : palette->border.b);
	drawBoxScreen(GFX_BOTTOM, x + 1, y + 1, CARD_WIDTH - 2, CARD_HEIGHT - 2,
		active ? palette->selection.r : palette->panel.r,
		active ? palette->selection.g : palette->panel.g,
		active ? palette->selection.b : palette->panel.b);
	drawBoxScreen(GFX_BOTTOM, x + 4, y + 3, 18, 18,
		palette->accent.r, palette->accent.g, palette->accent.b);
	draw_text_color(GFX_BOTTOM, x + 9, y + 8,
		&palette->selected_text, palette, "%s", icons[index - 1]);
	draw_text_color_fit(GFX_BOTTOM, x + 28, y + 4, CARD_WIDTH - 32,
		active ? &palette->selected_text : &palette->text,
		palette, "%s", label);
	draw_text_color_fit(GFX_BOTTOM, x + 28, y + 15, CARD_WIDTH - 32,
		&palette->muted, palette, "%s", value);
}

static void draw_main_menu(const padlink_settings_t *settings, int selected)
{
	const padlink_palette_t *palette = padlink_theme_get(settings->theme);
	char profile[32], skin[32], touch[24], display[24], blackout[24], theme[24];
	char deadzone[16], sensitivity[16];

	clear_theme_screen(settings, GFX_BOTTOM);
	drawBoxScreen(GFX_BOTTOM, 0, 0, 320, 4,
		palette->accent.r, palette->accent.g, palette->accent.b);
	draw_text(settings, GFX_BOTTOM, 9, 9, "CONFIGURAÇÕES");
	draw_text_color(GFX_BOTTOM, 236, 9, &palette->muted, palette, "PADLINK");

	drawBoxScreen(GFX_BOTTOM, 8, 31, 304, 26,
		selected == 0 ? palette->accent.r : palette->border.r,
		selected == 0 ? palette->accent.g : palette->border.g,
		selected == 0 ? palette->accent.b : palette->border.b);
	drawBoxScreen(GFX_BOTTOM, 9, 32, 302, 24,
		selected == 0 ? palette->selection.r : palette->header.r,
		selected == 0 ? palette->selection.g : palette->header.g,
		selected == 0 ? palette->selection.b : palette->header.b);
	draw_text_color(GFX_BOTTOM, 18, 40,
		selected == 0 ? &palette->selected_text : &palette->text,
		palette, "INICIAR PADLINK");
	draw_text_color(GFX_BOTTOM, 223, 40, &palette->positive, palette, "CONECTAR >");

	snprintf(profile, sizeof(profile), "%s", profile_names[settings->profile]);
	snprintf(skin, sizeof(skin), "%s", skin_names[settings->controller_skin]);
	snprintf(touch, sizeof(touch), "%s",
		touch_mode_name(settings->touchscreen_right_stick));
	snprintf(deadzone, sizeof(deadzone), "%u%%", (unsigned int)settings->analog_deadzone);
	snprintf(sensitivity, sizeof(sensitivity), "%u%%", (unsigned int)settings->analog_sensitivity);
	snprintf(display, sizeof(display), "%s", display_names[settings->menu_display]);
	snprintf(blackout, sizeof(blackout), "%s",
		settings->blackout_unused ? "SIM" : "NÃO");
	snprintf(theme, sizeof(theme), "%s", padlink_theme_name(settings->theme));

	draw_card(settings, 1, selected, "PERFIL", profile);
	draw_card(settings, 2, selected, "CONTROLE", skin);
	draw_card(settings, 3, selected, "MAPEAMENTO", "EDITAR BOTÕES");
	draw_card(settings, 4, selected, "ENTRADA DIR.", touch);
	draw_card(settings, 5, selected, "TELA DO MENU", display);
	draw_card(settings, 6, selected, "OCULTAR TELA", blackout);
	draw_card(settings, 7, selected, "TEMA", theme);
	draw_card(settings, 8, selected, "TESTE INPUT", "ABRIR TESTE");
	draw_card(settings, 9, selected, "SALVAR AJUSTES", "SALVAR NO SD");
	draw_card(settings, 10, selected, "ZONA MORTA", deadzone);
	draw_card(settings, 11, selected, "SENSIBILIDADE", sensitivity);
	draw_card(settings, 12, selected, "SAIR", "FECHAR PADLINK");
	draw_text_color(GFX_BOTTOM, 9, 224, &palette->muted, palette,
		"TOQUE: ABRIR  |  DIRECIONAL: MOVER");
}

static void draw_mapping_screen(const padlink_settings_t *settings,
	int selected)
{
	const padlink_palette_t *palette = padlink_theme_get(settings->theme);
	int i;

	clear_theme_screen(settings, GFX_BOTTOM);
	drawBoxScreen(GFX_BOTTOM, 0, 0, 320, 4,
		palette->accent.r, palette->accent.g, palette->accent.b);
	draw_text(settings, GFX_BOTTOM, 9, 9, "MAPEAMENTO");
	draw_text_color(GFX_BOTTOM, 218, 9, &palette->muted, palette, "CONTROLE PRO");
	for (i = 0; i < PADLINK_BUTTON_TARGET_COUNT; i++)
	{
		int col = i / 7;
		int row = i % 7;
		int x = col == 0 ? 8 : 162;
		int y = 34 + row * 26;
		bool active = i == selected;

		drawBoxScreen(GFX_BOTTOM, x, y, CARD_WIDTH, 23,
			active ? palette->accent.r : palette->border.r,
			active ? palette->accent.g : palette->border.g,
			active ? palette->accent.b : palette->border.b);
		drawBoxScreen(GFX_BOTTOM, x + 1, y + 1, CARD_WIDTH - 2, 21,
			active ? palette->selection.r : palette->panel.r,
			active ? palette->selection.g : palette->panel.g,
			active ? palette->selection.b : palette->panel.b);
		draw_text_color_fit(GFX_BOTTOM, x + 6, y + 7, 78,
			active ? &palette->selected_text : &palette->text,
			palette, "%s", target_names[i]);
		draw_text_color_fit(GFX_BOTTOM, x + 91, y + 7, 53,
			&palette->info, palette, "= %s", source_names[settings->button_map[i]]);
	}
	draw_text_color(GFX_BOTTOM, 9, 222, &palette->muted, palette,
		"TOQUE: ALTERAR  |  B: VOLTAR");
}

static void draw_input_test(const padlink_settings_t *settings)
{
	const padlink_palette_t *palette = padlink_theme_get(settings->theme);
	circlePosition circle;
	touchPosition touch;
	u32 keys;
	char line[64];

	hidCircleRead(&circle);
	hidTouchRead(&touch);
	keys = hidKeysHeld();
	clear_theme_screen(settings, GFX_BOTTOM);
	drawBoxScreen(GFX_BOTTOM, 0, 0, 320, 4,
		palette->accent.r, palette->accent.g, palette->accent.b);
	draw_text(settings, GFX_BOTTOM, 9, 9, "TESTE DE ENTRADA");
	draw_text_color_fit(GFX_BOTTOM, 9, 39, 302, &palette->muted, palette,
		"BOTÕES  A:%s B:%s X:%s Y:%s",
		(keys & KEY_A) ? "SIM" : "--", (keys & KEY_B) ? "SIM" : "--",
		(keys & KEY_X) ? "SIM" : "--", (keys & KEY_Y) ? "SIM" : "--");
	draw_text_color(GFX_BOTTOM, 9, 61, &palette->muted, palette,
		"OMBROS  L:%s R:%s",
		(keys & KEY_L) ? "SIM" : "--", (keys & KEY_R) ? "SIM" : "--");
	draw_text_color(GFX_BOTTOM, 9, 83, &palette->muted, palette,
		"SISTEMA  INIC:%s SEL:%s",
		(keys & KEY_START) ? "SIM" : "--", (keys & KEY_SELECT) ? "SIM" : "--");
	draw_text_color(GFX_BOTTOM, 9, 105, &palette->muted, palette,
		"D-PAD  C:%s B:%s E:%s D:%s",
		(keys & KEY_DUP) ? "SIM" : "--", (keys & KEY_DDOWN) ? "SIM" : "--",
		(keys & KEY_DLEFT) ? "SIM" : "--", (keys & KEY_DRIGHT) ? "SIM" : "--");
	snprintf(line, sizeof(line), "ANALÓGICO: %d / %d", circle.dx, circle.dy);
	draw_text(settings, GFX_BOTTOM, 9, 135, "%s", line);
	if (keys & KEY_TOUCH)
		snprintf(line, sizeof(line), "TOQUE: %u / %u", touch.px, touch.py);
	else
		snprintf(line, sizeof(line), "TOQUE: SOLTO");
	draw_text(settings, GFX_BOTTOM, 9, 157, "%s", line);
	drawBoxScreen(GFX_BOTTOM, 8, 197, 304, 29,
		palette->accent.r, palette->accent.g, palette->accent.b);
	drawBoxScreen(GFX_BOTTOM, 9, 198, 302, 27,
		palette->selection.r, palette->selection.g, palette->selection.b);
	draw_text_color(GFX_BOTTOM, 19, 208, &palette->selected_text, palette,
		"VOLTAR AO MENU");
}

static void draw_all(const padlink_settings_t *settings, int selected,
	bool editing_mapping, int mapping_selected, bool input_test)
{
	draw_dashboard(settings, GFX_TOP);
	if (input_test)
		draw_input_test(settings);
	else if (editing_mapping)
		draw_mapping_screen(settings, mapping_selected);
	else
		draw_main_menu(settings, selected);
}

static int cycle_value(int value, int count, int direction)
{
	return (value + count + direction) % count;
}

bool padlink_menu_run(padlink_settings_t *settings)
{
	int selected = 0;
	int mapping_selected = 0;
	bool editing_mapping = false;
	bool input_test = false;
	u32 frame_counter = 0;

	if (settings == NULL)
		return false;
	if (settings->controller_skin >= PADLINK_CONTROLLER_SKIN_COUNT)
		settings->controller_skin = 0;

	while (aptMainLoop())
	{
		u32 keys, held_keys, touch_edge;
		touchPosition touch;
		bool redraw = frame_counter == 0;
		bool activate = false;
		bool touched = false;

		hidScanInput();
		held_keys = hidKeysHeld();
		keys = hidKeysDown();

		/*
		 * Global menu-level exit shortcut. Check held state rather than only
		 * key-down edges so START + SELECT works consistently on every menu
		 * page, including input test and button-mapping screens.
		 */
		if ((held_keys & (KEY_START | KEY_SELECT))
			== (KEY_START | KEY_SELECT))
		{
			padlink_settings_save(settings);
			return false;
		}

		touch_edge = keys & KEY_TOUCH;
		hidTouchRead(&touch);

		if (input_test)
		{
			if (keys & KEY_B)
			{
				input_test = false;
				redraw = true;
			}
			if (touch_edge && touch.py >= 195)
			{
				input_test = false;
				redraw = true;
			}
			if ((frame_counter % 4) == 0)
				redraw = true;
		}
		else if (editing_mapping)
		{
			if (keys & KEY_DUP)
				mapping_selected = (mapping_selected + PADLINK_BUTTON_TARGET_COUNT - 1)
					% PADLINK_BUTTON_TARGET_COUNT;
			if (keys & KEY_DDOWN)
				mapping_selected = (mapping_selected + 1) % PADLINK_BUTTON_TARGET_COUNT;
			if (keys & KEY_DLEFT)
				settings->button_map[mapping_selected] =
					cycle_value(settings->button_map[mapping_selected],
						PADLINK_BUTTON_SOURCE_COUNT, -1);
			if (keys & KEY_DRIGHT)
				settings->button_map[mapping_selected] =
					cycle_value(settings->button_map[mapping_selected],
						PADLINK_BUTTON_SOURCE_COUNT, 1);
			if (keys & KEY_A)
				settings->button_map[mapping_selected] =
					cycle_value(settings->button_map[mapping_selected],
						PADLINK_BUTTON_SOURCE_COUNT, 1);
			if (touch_edge && touch.py >= 34 && touch.py < 216)
			{
				int col = touch.px >= 160 ? 1 : 0;
				int row = (touch.py - 34) / 26;
				int hit = col * 7 + row;

				if (hit >= 0 && hit < PADLINK_BUTTON_TARGET_COUNT)
				{
					mapping_selected = hit;
					settings->button_map[hit] =
						cycle_value(settings->button_map[hit],
							PADLINK_BUTTON_SOURCE_COUNT, 1);
					touched = true;
				}
			}
			if (keys & KEY_B)
				editing_mapping = false;
			if (keys || touched)
				redraw = true;
			if (keys & (KEY_DLEFT | KEY_DRIGHT | KEY_A))
				settings->custom_mapping = 1;
			if (touched)
				settings->custom_mapping = 1;
		}
		else
		{
			if (keys & KEY_DUP)
				selected = selected == 0 ? MENU_ITEM_COUNT - 1 : selected - 1;
			if (keys & KEY_DDOWN)
				selected = (selected + 1) % MENU_ITEM_COUNT;
			if (keys & KEY_DLEFT)
			{
				if (selected == 1)
					apply_profile(settings, cycle_value(settings->profile, 3, -1));
				else if (selected == 2)
					settings->controller_skin = cycle_controller_skin(
						settings->controller_skin, -1);
				else if (selected == 4)
					settings->touchscreen_right_stick = cycle_value(
						settings->touchscreen_right_stick, 4, -1);
				else if (selected == 10)
					settings->analog_deadzone = cycle_value(
						settings->analog_deadzone / 5, 9, -1) * 5;
				else if (selected == 11)
					settings->analog_sensitivity = 50 + cycle_value(
						(settings->analog_sensitivity - 50) / 10, 11, -1) * 10;
				else if (selected == 5)
					settings->menu_display = cycle_value(settings->menu_display, 3, -1);
				else if (selected == 7)
					settings->theme = cycle_value(settings->theme, PADLINK_THEME_COUNT, -1);
			}
			if (keys & KEY_DRIGHT)
			{
				if (selected == 1)
					apply_profile(settings, cycle_value(settings->profile, 3, 1));
				else if (selected == 2)
					settings->controller_skin = cycle_controller_skin(
						settings->controller_skin, 1);
				else if (selected == 4)
					settings->touchscreen_right_stick = cycle_value(
						settings->touchscreen_right_stick, 4, 1);
				else if (selected == 10)
					settings->analog_deadzone = cycle_value(
						settings->analog_deadzone / 5, 9, 1) * 5;
				else if (selected == 11)
					settings->analog_sensitivity = 50 + cycle_value(
						(settings->analog_sensitivity - 50) / 10, 11, 1) * 10;
				else if (selected == 5)
					settings->menu_display = cycle_value(settings->menu_display, 3, 1);
				else if (selected == 7)
					settings->theme = cycle_value(settings->theme, PADLINK_THEME_COUNT, 1);
			}
			if (touch_edge)
			{
				if (touch.py >= 31 && touch.py < 58)
				{
					selected = 0;
					activate = true;
					touched = true;
				}
				else if (touch.py >= CARD_Y && touch.py < 221)
				{
					int col = touch.px >= 160 ? 1 : 0;
					int row = (touch.py - CARD_Y) / CARD_STEP;
					int hit = 1 + row * 2 + col;

					if (hit >= 1 && hit <= 12)
					{
						selected = hit;
						activate = true;
						touched = true;
					}
				}
			}
			if ((keys & KEY_A) || activate)
			{
				switch (selected)
				{
					case 0:
						padlink_settings_save(settings);
						return true;
					case 1:
						apply_profile(settings, cycle_value(settings->profile, 3, 1));
						break;
					case 2:
						settings->controller_skin = cycle_controller_skin(
						settings->controller_skin, 1);
						break;
					case 3:
						editing_mapping = true;
						mapping_selected = 0;
						break;
					case 4:
						settings->touchscreen_right_stick = cycle_value(
							settings->touchscreen_right_stick, 4, 1);
						break;
					case 5:
						settings->menu_display = cycle_value(settings->menu_display, 3, 1);
						break;
					case 6:
						settings->blackout_unused = !settings->blackout_unused;
						break;
					case 7:
						settings->theme = cycle_value(settings->theme, PADLINK_THEME_COUNT, 1);
						break;
					case 8:
						input_test = true;
						break;
					case 9:
						padlink_settings_save(settings);
						break;
					case 10:
						settings->analog_deadzone = cycle_value(
							settings->analog_deadzone / 5, 9, 1) * 5;
						break;
					case 11:
						settings->analog_sensitivity = 50 + cycle_value(
							(settings->analog_sensitivity - 50) / 10, 11, 1) * 10;
						break;
					case 12:
						padlink_settings_save(settings);
						return false;
				}
			}
			if (keys || touched)
				redraw = true;
		}

		if (redraw)
		{
			draw_all(settings, selected, editing_mapping,
				mapping_selected, input_test);
			gfxFlushBuffers();
			gfxSwapBuffers();
		}
		gspWaitForVBlank();
		frame_counter++;
	}
	return false;
}
