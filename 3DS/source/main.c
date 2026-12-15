#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <malloc.h>
#include <errno.h>
#include <ctype.h>
#include <stdarg.h>

#include <3ds.h>
#include "drawing.h"
#include "wireless.h"
#include "protocol.h"
#include "settings.h"
#include "theme.h"
#include "virtual_pad.h"

// Read and validate the server IPv4 address from the SD card.
// Accept a UTF-8 BOM and surrounding whitespace so files saved by common
// Windows editors do not silently break the static-IP fallback.

static bool app_screen_selected(const padlink_settings_t *settings,
	gfxScreen_t screen)
{
	if (settings->menu_display == PADLINK_MENU_DISPLAY_BOTH)
		return true;
	if (settings->menu_display == PADLINK_MENU_DISPLAY_TOP)
		return screen == GFX_TOP;
	return screen == GFX_BOTTOM;
}

static void clear_app_screens(const padlink_settings_t *settings)
{
	gfxScreen_t screens[2] = { GFX_TOP, GFX_BOTTOM };
	const padlink_palette_t *palette = padlink_theme_get(settings->theme);
	int i;

	for (i = 0; i < 2; i++)
	{
		u16 height = 0;

		gfxGetFramebuffer(screens[i], GFX_LEFT, NULL, &height);
		clearScreenColorOn(screens[i], palette->background.r,
			palette->background.g, palette->background.b);
		if (!app_screen_selected(settings, screens[i]) && !settings->blackout_unused)
		{
			drawBoxScreen(screens[i], 7, 7, height - 14, 226,
				palette->border.r, palette->border.g, palette->border.b);
			drawBoxScreen(screens[i], 8, 8, height - 16, 224,
				palette->panel.r, palette->panel.g, palette->panel.b);
			drawBoxScreen(screens[i], 8, 8, height - 16, 24,
				palette->header.r, palette->header.g, palette->header.b);
			drawStringScreenColor(screens[i], 16, 16,
				palette->selected_text.r, palette->selected_text.g, palette->selected_text.b,
				palette->shadow.r, palette->shadow.g, palette->shadow.b, "SYS-PADLINK");
			drawStringScreenColor(screens[i], 12, 60,
				palette->text.r, palette->text.g, palette->text.b,
				palette->shadow.r, palette->shadow.g, palette->shadow.b, "TELA DE STATUS");
			drawStringScreenColor(screens[i], 12, 80,
				palette->muted.r, palette->muted.g, palette->muted.b,
				palette->shadow.r, palette->shadow.g, palette->shadow.b,
				"MENU NA TELA %s",
				settings->menu_display == PADLINK_MENU_DISPLAY_TOP ? "SUPERIOR" : "INFERIOR");
			drawStringScreenColor(screens[i], 12, 120,
				palette->muted.r, palette->muted.g, palette->muted.b,
				palette->shadow.r, palette->shadow.g, palette->shadow.b,
				"OCULTAR TELA: NÃO");
		}
	}
}

static void draw_app_string(const padlink_settings_t *settings,
	int x, int y, const char *format, ...)
{
	gfxScreen_t screens[2] = { GFX_TOP, GFX_BOTTOM };
	const padlink_palette_t *palette = padlink_theme_get(settings->theme);
	char line[192];
	va_list args;
	int i;

	va_start(args, format);
	vsnprintf(line, sizeof(line), format, args);
	va_end(args);
	for (i = 0; i < 2; i++)
		if (app_screen_selected(settings, screens[i]))
			drawStringScreenColor(screens[i], x, y,
				palette->text.r, palette->text.g, palette->text.b,
				palette->shadow.r, palette->shadow.g, palette->shadow.b,
				"%s", line);
}


static void app_draw_text(gfxScreen_t screen, int x, int y,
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

static void app_draw_text_fit(gfxScreen_t screen, int x, int y,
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

static void app_draw_panel(gfxScreen_t screen, int x, int y,
	int width, int height, const char *title,
	const padlink_palette_t *palette)
{
	drawBoxScreen(screen, x, y, width, height,
		palette->border.r, palette->border.g, palette->border.b);
	drawBoxScreen(screen, x + 1, y + 1, width - 2, height - 2,
		palette->panel.r, palette->panel.g, palette->panel.b);
	drawBoxScreen(screen, x + 1, y + 1, width - 2, 21,
		palette->header.r, palette->header.g, palette->header.b);
	app_draw_text_fit(screen, x + 8, y + 7, width - 16,
		&palette->text, palette, "%s", title);
}

#define PADLINK_STOP_BUTTON_X 244
#define PADLINK_STOP_BUTTON_Y 0
#define PADLINK_STOP_BUTTON_W 72
#define PADLINK_STOP_BUTTON_H 18

static void draw_stop_button(const padlink_palette_t *palette)
{
	drawBoxScreen(GFX_BOTTOM, PADLINK_STOP_BUTTON_X, PADLINK_STOP_BUTTON_Y,
		PADLINK_STOP_BUTTON_W, PADLINK_STOP_BUTTON_H,
		palette->accent.r, palette->accent.g, palette->accent.b);
	drawBoxScreen(GFX_BOTTOM, PADLINK_STOP_BUTTON_X + 2,
		PADLINK_STOP_BUTTON_Y + 2, PADLINK_STOP_BUTTON_W - 4,
		PADLINK_STOP_BUTTON_H - 4,
		palette->selection.r, palette->selection.g, palette->selection.b);
	app_draw_text(GFX_BOTTOM, PADLINK_STOP_BUTTON_X + 13,
		PADLINK_STOP_BUTTON_Y + 5, &palette->selected_text, palette, "PARAR");
}

static bool stop_button_touched(const touchPosition *touch, bool touch_active)
{
	return touch_active && touch != NULL
		&& touch->px >= PADLINK_STOP_BUTTON_X
		&& touch->px < PADLINK_STOP_BUTTON_X + PADLINK_STOP_BUTTON_W
		&& touch->py >= PADLINK_STOP_BUTTON_Y
		&& touch->py < PADLINK_STOP_BUTTON_Y + PADLINK_STOP_BUTTON_H;
}

static void draw_virtual_pad_ui(const padlink_settings_t *settings,
    const touchPosition *touch, bool touch_active)
{
    const padlink_palette_t *palette = padlink_theme_get(settings->theme);
    u32 active_mask = (touch_active && touch != NULL)
        ? padlink_virtual_pad_key_at(touch->px, touch->py) : 0;
    unsigned int i;

    clearScreenColorOn(GFX_BOTTOM, palette->background.r,
        palette->background.g, palette->background.b);
    drawBoxScreen(GFX_BOTTOM, 0, 0, 320, 4,
        palette->accent.r, palette->accent.g, palette->accent.b);
    app_draw_text(GFX_BOTTOM, 9, 7, &palette->text, palette,
        "CONTROLE VIRTUAL");
    draw_stop_button(palette);

    for (i = 0; i < PADLINK_VPAD_BUTTON_COUNT; i++)
    {
        const padlink_virtual_pad_button_t *button =
            &padlink_virtual_pad_buttons[i];
        bool pressed = (active_mask & button->mask) != 0;
        const padlink_color_t *edge = pressed
            ? &palette->positive : &palette->border;
        const padlink_color_t *fill = pressed
            ? &palette->selection : &palette->panel;

        drawBoxScreen(GFX_BOTTOM, button->x, button->y,
            button->width, button->height, edge->r, edge->g, edge->b);
        drawBoxScreen(GFX_BOTTOM, button->x + 1, button->y + 1,
            button->width - 2, button->height - 2,
            fill->r, fill->g, fill->b);
        app_draw_text(GFX_BOTTOM, button->x + 8, button->y + 8,
            pressed ? &palette->selected_text : &palette->text,
            palette, "%s", button->label);
    }

    app_draw_text(GFX_BOTTOM, 105, 82, &palette->muted, palette,
        "TOQUE NOS BOTÕES");
    app_draw_text(GFX_BOTTOM, 81, 166, &palette->muted, palette,
        "SEGURE PARA USAR");
    app_draw_text(GFX_BOTTOM, 43, 211, &palette->muted, palette,
        "UM TOQUE POR VEZ");
}

static void draw_active_connection_ui(const padlink_settings_t *settings,
	const char *server_ip, u32 tx_count, u32 rx_count, u32 keys,
	const circlePosition *circle_pad, const payload *input,
	const touchPosition *touch, bool touch_active,
	const char *switch_status, const char *last_ack,
	bool discovery_ok, bool status_probe_ok,
	bool cstick_available, bool battery_valid, u8 battery_level,
	u8 wifi_strength, bool brightness_valid, u32 brightness_raw)
{
	const padlink_palette_t *palette = padlink_theme_get(settings->theme);
	const padlink_color_t *link_color = rx_count > 0
		? &palette->positive : &palette->info;
	const char *link_state = rx_count > 0 ? "CONECTADO" : "AGUARDANDO";
	static const char *skin_names[PADLINK_CONTROLLER_SKIN_COUNT] =
		{ "SWITCH PRO", "JOY-CON", "DUALSENSE", "XBOX", "STEAM", "RETRO",
		  "JOY-CON ESQ.", "JOY-CON DIR." };
	static const char *profile_names[] =
		{ "PADRÃO", "TROCA A/B", "TROCA X/Y" };
	char ack_line[32];
	char switch_line[32];
	char lcd_line[24];
	const char *right_input_state;
	unsigned int skin = settings->controller_skin;
	unsigned int profile = settings->profile;

	if (skin >= PADLINK_CONTROLLER_SKIN_COUNT)
		skin = 0;
	if (profile >= 3)
		profile = 0;
	if (last_ack != NULL && strcmp(last_ack, "PROTOCOLO V2 ATIVO") == 0)
		snprintf(ack_line, sizeof(ack_line), "PROTOCOLO V2 ATIVO");
	else if (last_ack != NULL && strcmp(last_ack, "ESTADO RECEBIDO") == 0)
		snprintf(ack_line, sizeof(ack_line), "ESTADO RECEBIDO");
	else if (last_ack != NULL && strcmp(last_ack, "SEM RESPOSTA DO SWITCH") == 0)
		snprintf(ack_line, sizeof(ack_line), "SEM RESPOSTA DO SWITCH");
	else
		snprintf(ack_line, sizeof(ack_line), "%.25s",
			last_ack != NULL ? last_ack : "NENHUM");
	if (switch_status != NULL
		&& strncmp(switch_status, "PADLINK_STATUS", sizeof("PADLINK_STATUS") - 1) == 0)
		snprintf(switch_line, sizeof(switch_line), "SWITCH RESPONDEU");
	else if (switch_status != NULL
		&& (strstr(switch_status, "NO SWITCH REPLY") != NULL
			|| strstr(switch_status, "TIMEOUT") != NULL))
		snprintf(switch_line, sizeof(switch_line), "SEM RESPOSTA");
	else if (switch_status != NULL && strstr(switch_status, "INVALID SWITCH IP") != NULL)
		snprintf(switch_line, sizeof(switch_line), "IP DO SWITCH INVÁLIDO");
	else if (switch_status != NULL && strstr(switch_status, "SEND ERROR") != NULL)
		snprintf(switch_line, sizeof(switch_line), "ERRO AO CONSULTAR");
	else if (switch_status != NULL && strstr(switch_status, "POLL ERROR") != NULL)
		snprintf(switch_line, sizeof(switch_line), "ERRO NA LEITURA");
	else if (switch_status != NULL && strstr(switch_status, "RECV ERROR") != NULL)
		snprintf(switch_line, sizeof(switch_line), "ERRO AO RECEBER");
	else if (switch_status != NULL && strstr(switch_status, "UNEXPECTED DATAGRAM") != NULL)
		snprintf(switch_line, sizeof(switch_line), "RESPOSTA INESPERADA");
	else if (switch_status != NULL && strstr(switch_status, "DISCOVERY") != NULL)
		snprintf(switch_line, sizeof(switch_line), "BUSCA SEM RESPOSTA");
	else
		snprintf(switch_line, sizeof(switch_line), "%.28s",
			switch_status != NULL ? switch_status : "SEM STATUS");

	if (settings->touchscreen_right_stick == PADLINK_TOUCH_MODE_OFF)
		right_input_state = "DESATIVADO";
	else if (settings->touchscreen_right_stick == PADLINK_TOUCH_MODE_RIGHT_STICK)
		right_input_state = (keys & KEY_TOUCH) ? "TOQUE ATIVO" : "TOQUE PRONTO";
	else if (settings->touchscreen_right_stick == PADLINK_TOUCH_MODE_VIRTUAL_PAD)
		right_input_state = "PAD VIRTUAL";
	else
		right_input_state = cstick_available ? "C-STICK OK" : "C-STICK AUS.";

	if (brightness_valid)
		snprintf(lcd_line, sizeof(lcd_line), "LCD %02lX",
			(unsigned long)brightness_raw);
	else
		snprintf(lcd_line, sizeof(lcd_line), "LCD N/D");

	if (app_screen_selected(settings, GFX_TOP))
	{
		clearScreenColorOn(GFX_TOP, palette->background.r,
			palette->background.g, palette->background.b);
		drawBoxScreen(GFX_TOP, 0, 0, 400, 4,
			palette->accent.r, palette->accent.g, palette->accent.b);
		app_draw_text(GFX_TOP, 10, 9, &palette->text, palette, "SYS-PADLINK");
		app_draw_text(GFX_TOP, 125, 9, &palette->muted, palette,
			"3DS  <->  CONTROLE SWITCH");

		app_draw_panel(GFX_TOP, 8, 31, 234, 178,
			"CONTROLE ATIVO", palette);
		drawControllerScreen(GFX_TOP, 46, 55,
			settings->controller_skin, settings->profile);
		app_draw_text_fit(GFX_TOP, 18, 173, 210, &palette->muted, palette,
			"MODELO: %s", skin_names[skin]);
		app_draw_text_fit(GFX_TOP, 18, 187, 210, &palette->muted, palette,
			"PERFIL: %s", profile_names[profile]);
		app_draw_text_fit(GFX_TOP, 18, 200, 210, &palette->muted, palette,
			"BOTÕES: %s", settings->custom_mapping ? "PERSONAL." : "PADRÃO");

		app_draw_panel(GFX_TOP, 248, 31, 144, 178,
			"CONEXÃO", palette);
		app_draw_text(GFX_TOP, 260, 64, link_color, palette,
			"%s", link_state);
		app_draw_text(GFX_TOP, 260, 82, &palette->muted, palette,
			"IP DO SWITCH");
		app_draw_text(GFX_TOP, 260, 96, &palette->text, palette,
			"%.18s", server_ip != NULL ? server_ip : "DESCONHECIDO");
		drawBoxScreen(GFX_TOP, 260, 116, 118, 1,
			palette->border.r, palette->border.g, palette->border.b);
		app_draw_text(GFX_TOP, 260, 128, &palette->muted, palette,
			"ENV %lu", (unsigned long)tx_count);
		app_draw_text(GFX_TOP, 260, 145, &palette->muted, palette,
			"REC %lu", (unsigned long)rx_count);
		app_draw_text(GFX_TOP, 260, 163, &palette->muted, palette,
			"%s WIFI %u/3", discovery_ok ? "BUSCA" : "IP",
			(unsigned int)wifi_strength);
		if (battery_valid)
			app_draw_text(GFX_TOP, 260, 180, &palette->muted, palette,
				"BAT %u%%", (unsigned int)battery_level);
		else
			app_draw_text(GFX_TOP, 260, 180, &palette->muted, palette,
				"BAT N/D");
		app_draw_text(GFX_TOP, 260, 196, &palette->muted, palette,
			"%s %s", status_probe_ok ? "RESPOSTA OK" : "SEM STATUS",
			lcd_line);
		app_draw_text(GFX_TOP, 10, 222, &palette->muted, palette,
			"START + SELECT: SAIR");
	}

	if (settings->touchscreen_right_stick == PADLINK_TOUCH_MODE_VIRTUAL_PAD)
		draw_virtual_pad_ui(settings, touch, touch_active);
	else if (app_screen_selected(settings, GFX_BOTTOM))
	{
		clearScreenColorOn(GFX_BOTTOM, palette->background.r,
			palette->background.g, palette->background.b);
		drawBoxScreen(GFX_BOTTOM, 0, 0, 320, 4,
			palette->accent.r, palette->accent.g, palette->accent.b);
		app_draw_text(GFX_BOTTOM, 9, 9, &palette->text, palette,
			"DADOS DO CONTROLE");
		draw_stop_button(palette);

		app_draw_panel(GFX_BOTTOM, 8, 32, 148, 62,
			"ANALÓG. ESQ.", palette);
		app_draw_text(GFX_BOTTOM, 18, 63, &palette->text, palette,
			"X %d", circle_pad != NULL ? circle_pad->dx : 0);
		app_draw_text(GFX_BOTTOM, 84, 63, &palette->text, palette,
			"Y %d", circle_pad != NULL ? circle_pad->dy : 0);

		app_draw_panel(GFX_BOTTOM, 164, 32, 148, 62,
			"ANALÓG. DIR.", palette);
		app_draw_text(GFX_BOTTOM, 174, 63, &palette->text, palette,
			"X %d", input != NULL ? input->analog_right_x : 0);
		app_draw_text(GFX_BOTTOM, 240, 63, &palette->text, palette,
			"Y %d", input != NULL ? input->analog_right_y : 0);

		app_draw_panel(GFX_BOTTOM, 8, 102, 148, 62,
			"REDE", palette);
		app_draw_text(GFX_BOTTOM, 18, 132, &palette->positive, palette,
			"TX %lu", (unsigned long)tx_count);
		app_draw_text(GFX_BOTTOM, 84, 132, &palette->positive, palette,
			"RX %lu", (unsigned long)rx_count);

		app_draw_panel(GFX_BOTTOM, 164, 102, 148, 62,
			"ENTRADA DIR.", palette);
		app_draw_text(GFX_BOTTOM, 174, 132, &palette->text, palette,
			"%s", right_input_state);

		app_draw_panel(GFX_BOTTOM, 8, 172, 304, 51,
			"ÚLTIMA RESPOSTA", palette);
		app_draw_text(GFX_BOTTOM, 18, 201, &palette->muted, palette,
			"ACK: %.27s", ack_line);
		app_draw_text(GFX_BOTTOM, 18, 213, &palette->muted, palette,
			"SW: %.28s", switch_line);
	}
	else if (!settings->blackout_unused)
		draw_stop_button(palette);
}

static char *readSettings(void)
{
	FILE		*file;
	static char	server_ip[INET_ADDRSTRLEN];
	char		line[64];
	char		*start;
	char		*end;
	size_t		length;

	file = fopen("sdmc:/3ds/padlink.ini", "r");
	if (file == NULL)
		return NULL;
	while (fgets(line, sizeof(line), file) != NULL)
	{
		start = line;
		if (strlen(start) >= 3
			&& (unsigned char)start[0] == 0xEF
			&& (unsigned char)start[1] == 0xBB
			&& (unsigned char)start[2] == 0xBF)
			start += 3;
		while (*start != '\0' && isspace((unsigned char)*start))
			start++;
		end = start + strlen(start);
		while (end > start && isspace((unsigned char)end[-1]))
			*--end = '\0';
		if (*start == '\0' || *start == '#' || *start == ';')
			continue ;
		length = (size_t)(end - start);
		if (length >= sizeof(server_ip))
			break ;
		memcpy(server_ip, start, length + 1);
		if (inet_pton(AF_INET, server_ip, &(struct in_addr){0}) == 1)
		{
			fclose(file);
			return server_ip;
		}
		break ;
	}
	fclose(file);
	return NULL;
}

static bool probe_switch_status(int sock, const char *server_ip,
	char *response, size_t response_size)
{
	struct sockaddr_in server_addr;
	struct pollfd status_poll;
	ssize_t sent;
	ssize_t received;
	int poll_result;

	memset(&server_addr, 0, sizeof(server_addr));
	server_addr.sin_family = AF_INET;
	server_addr.sin_port = htons(PORT);
	if (inet_pton(AF_INET, server_ip, &server_addr.sin_addr) != 1)
	{
		snprintf(response, response_size, "STATUS: INVALID SWITCH IP");
		return false;
	}
	sent = sendto(sock, "PADLINK_STATUS", sizeof("PADLINK_STATUS") - 1,
		0, (struct sockaddr *)&server_addr, sizeof(server_addr));
	if (sent != (ssize_t)(sizeof("PADLINK_STATUS") - 1))
	{
		snprintf(response, response_size, "STATUS: SEND ERROR %d", errno);
		return false;
	}

	/* Use the same poll + blocking-recv sequence that succeeded in discovery. */
	status_poll.fd = sock;
	status_poll.events = POLLIN;
	status_poll.revents = 0;
	poll_result = poll(&status_poll, 1, 600);
	if (poll_result == 0)
	{
		snprintf(response, response_size, "STATUS: NO SWITCH REPLY");
		return false;
	}
	if (poll_result < 0)
	{
		snprintf(response, response_size, "STATUS: POLL ERROR %d", errno);
		return false;
	}
	if ((status_poll.revents & POLLIN) == 0)
	{
		snprintf(response, response_size, "STATUS: POLL FLAGS %04X",
			(unsigned int)status_poll.revents);
		return false;
	}
	received = recvfrom(sock, response, response_size - 1, 0, NULL, NULL);
	if (received <= 0)
	{
		snprintf(response, response_size, "STATUS: RECV ERROR %d", errno);
		return false;
	}
	response[received] = '\0';
	if (strncmp(response, "PADLINK_STATUS",
		sizeof("PADLINK_STATUS") - 1) != 0)
	{
		snprintf(response, response_size, "STATUS: UNEXPECTED DATAGRAM");
		return false;
	}
	return true;
}

static ssize_t send_switch_status_query(int sock, const char *server_ip)
{
	struct sockaddr_in server_addr;

	memset(&server_addr, 0, sizeof(server_addr));
	server_addr.sin_family = AF_INET;
	server_addr.sin_port = htons(PORT);
	if (inet_pton(AF_INET, server_ip, &server_addr.sin_addr) != 1)
	{
		errno = EINVAL;
		return -1;
	}
	return sendto(sock, "PADLINK_STATUS", sizeof("PADLINK_STATUS") - 1,
		0, (struct sockaddr *)&server_addr, sizeof(server_addr));
}

static bool begin_v2_session(int sock, const char *server_ip)
{
    struct sockaddr_in server_addr;
    struct sockaddr_in reply_addr;
    struct pollfd pfd;
    socklen_t reply_len;
    char response[128], stale[128];
    const char hello[] = "PADLINK_V2_HELLO";
    const char ready[] = "PADLINK_V2_READY";
    ssize_t received;
    int attempt, poll_result;

    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(PORT);
    if (inet_pton(AF_INET, server_ip, &server_addr.sin_addr) != 1)
        return false;

    while (recvfrom(sock, stale, sizeof(stale), MSG_DONTWAIT, NULL, NULL) > 0)
        ;

    pfd.fd = sock;
    pfd.events = POLLIN;
    for (attempt = 0; attempt < 3; attempt++)
    {
        if (sendto(sock, hello, sizeof(hello) - 1, 0,
            (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0)
            continue;
        pfd.revents = 0;
        poll_result = poll(&pfd, 1, 400);
        if (poll_result <= 0 || !(pfd.revents & POLLIN))
            continue;
        memset(&reply_addr, 0, sizeof(reply_addr));
        reply_len = sizeof(reply_addr);
        received = recvfrom(sock, response, sizeof(response), 0,
            (struct sockaddr *)&reply_addr, &reply_len);
        if (received == (ssize_t)(sizeof(ready) - 1)
            && memcmp(response, ready, sizeof(ready) - 1) == 0
            && reply_addr.sin_addr.s_addr == server_addr.sin_addr.s_addr
            && reply_addr.sin_port == server_addr.sin_port)
            return true;
    }
    return false;
}

static void send_release_command(int sock, const char *server_ip)
{
	struct sockaddr_in server_addr;
	struct pollfd release_poll;
	char response[96];
	ssize_t received;

	if (sock < 0 || server_ip == NULL)
		return;
	memset(&server_addr, 0, sizeof(server_addr));
	server_addr.sin_family = AF_INET;
	server_addr.sin_port = htons(PORT);
	if (inet_pton(AF_INET, server_ip, &server_addr.sin_addr) != 1)
		return;
	if (sendto(sock, "PADLINK_RELEASE", sizeof("PADLINK_RELEASE") - 1,
		0, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0)
		return;

	release_poll.fd = sock;
	release_poll.events = POLLIN;
	release_poll.revents = 0;
	if (poll(&release_poll, 1, 150) > 0
		&& (release_poll.revents & POLLIN) != 0)
	{
		received = recvfrom(sock, response, sizeof(response),
			MSG_DONTWAIT, NULL, NULL);
		(void)received;
	}
}

int main(void)
{
	char		*server_ip = NULL;
	padlink_settings_t settings;
	u32		*soc_buffer = NULL;
	int		fs_initialized = 0;
	int		soc_initialized = 0;
	bool		irrst_initialized = false;
	bool		mcuhwc_initialized = false;
	bool		gsplcd_initialized = false;
	bool		battery_valid = false;
	bool		brightness_valid = false;
	u8		battery_level = 0;
	u8		wifi_strength = 0;
	u32		top_brightness_raw = 0;
	u32		frame_counter = 0;
	u32		tx_count = 0;
	u32		rx_count = 0;
	char		last_ack[96] = "AGUARDANDO ACK";
	char		switch_status[128] = "STATUS: NÃO CONSULTADO";
	char		receive_buffer[128];
	bool		status_probe_ok = false;
	bool		discovery_ok = false;
	bool		v2_session_ready = false;
	bool		stop_requested = false;
	u16		v2_sequence = 0;

	padlink_settings_defaults(&settings);
	socket_fd = -1;
	acInit();
	irrst_initialized = R_SUCCEEDED(irrstInit());
	mcuhwc_initialized = R_SUCCEEDED(mcuHwcInit());
	gsplcd_initialized = R_SUCCEEDED(gspLcdInit());
	gfxInitDefault();
	/* Keep both LCD framebuffers in the 3-byte BGR8 format expected by drawing.c. */

	/* Render into hidden framebuffers; present complete frames at VBlank. */
	gfxSetDoubleBuffering(GFX_TOP, true);
	gfxSetDoubleBuffering(GFX_BOTTOM, true);

	clear_app_screens(&settings);
	draw_app_string(&settings, 10, 10, "INICIANDO ARQUIVOS...");
	gfxFlushBuffers();
	gfxSwapBuffers();

	fsInit();
	fs_initialized = 1;

	restart_menu:
	server_ip = NULL;
	frame_counter = 0;
	tx_count = 0;
	rx_count = 0;
	v2_sequence = 0;
	status_probe_ok = false;
	discovery_ok = false;
	v2_session_ready = false;
	stop_requested = false;
	snprintf(last_ack, sizeof(last_ack), "AGUARDANDO ACK");
	snprintf(switch_status, sizeof(switch_status), "STATUS: NÃO CONSULTADO");

	// Show the setup menu before each transmission session.
	padlink_settings_load(&settings);
	if (!padlink_menu_run(&settings))
		goto exit;
	padlink_settings_save(&settings);

	if (!soc_initialized)
	{
		clear_app_screens(&settings);
		draw_app_string(&settings, 10, 10, "INICIANDO REDE...");
		gfxFlushBuffers();
		gfxSwapBuffers();

		// Keep SOC active when returning to the setup menu.
		soc_buffer = (u32 *)memalign(0x1000, 0x100000);
		if (soc_buffer == NULL || R_FAILED(socInit(soc_buffer, 0x100000)))
		{
			free(soc_buffer);
			soc_buffer = NULL;
			clear_app_screens(&settings);
			draw_app_string(&settings, 10, 10, "FALHA AO INICIAR A REDE.");
			draw_app_string(&settings, 10, 30, "START + SELECT: SAIR");
			gfxFlushBuffers();
			gfxSwapBuffers();
			svcSleepThread(2000000000LL);
			goto exit;
		}
		soc_initialized = 1;
	}

	while (aptMainLoop()) /* Wait for WiFi; break when WiFiStatus is truthy */
	{
		u32 wifiStatus = 0;
		ACU_GetWifiStatus(&wifiStatus);
		if (wifiStatus)
			break;

		hidScanInput();
		clear_app_screens(&settings);
		draw_app_string(&settings, 10, 10, "AGUARDANDO WI-FI...");
		draw_app_string(&settings, 10, 20, "FIQUE PERTO DO ROTEADOR");
		draw_app_string(&settings, 10, 30, "E ATIVE O WI-FI DO CONSOLE.");
		draw_app_string(&settings, 10, 50, "START + SELECT: SAIR");

		u32 keys = hidKeysHeld();
		if ((keys & KEY_START) && (keys & KEY_SELECT))
			goto exit;

		gfxFlushBuffers();
		gspWaitForVBlank();
		gfxSwapBuffers();
	}

	clear_app_screens(&settings);
	draw_app_string(&settings, 10, 10, "LENDO CONFIGURACOES...");
	gfxFlushBuffers();
	gfxSwapBuffers();

	socket_fd = open_socket(PORT);
	if (socket_fd < 0)
	{
		clear_app_screens(&settings);
		draw_app_string(&settings, 10, 10, "FALHA NA PORTA UDP %d.", PORT);
		draw_app_string(&settings, 10, 30, "ERRO: %d", errno);
		draw_app_string(&settings, 10, 50, "START + SELECT: SAIR");
		gfxFlushBuffers();
		gfxSwapBuffers();
		svcSleepThread(2000000000LL);
		goto exit;
	}

	/*
	 * Prefer the configured unicast address. Some 3DS SOC versions reject
	 * limited UDP broadcast with EACCES (errno 13), while unicast can still
	 * work. Do not let a failed broadcast block a direct-IP connection.
	 */
	server_ip = readSettings();
	if (server_ip != NULL)
	{
		snprintf(switch_status, sizeof(switch_status), "IP FIXO: %.18s",
			server_ip);
		status_probe_ok = probe_switch_status(socket_fd, server_ip,
			last_ack, sizeof(last_ack));
		if (status_probe_ok)
		{
			snprintf(switch_status, sizeof(switch_status), "%s", last_ack);
			rx_count++;
			snprintf(last_ack, sizeof(last_ack), "ESTADO RECEBIDO");
		}
		else
			snprintf(switch_status, sizeof(switch_status), "%s", last_ack);
	}
	else
	{
		server_ip = discover_server_ip(socket_fd, switch_status,
			sizeof(switch_status));
		discovery_ok = server_ip != NULL;

		if (server_ip == NULL)
		{
			clear_app_screens(&settings);
			draw_app_string(&settings, 10, 10, "SWITCH NÃO ENCONTRADO.");
			draw_app_string(&settings, 10, 20, "AJUSTE O IP EM padlink.ini.");
			draw_app_string(&settings, 10, 30, "EX.: 192.168.0.8");
			gfxFlushBuffers();
			gfxSwapBuffers();
			svcSleepThread(3000000000LL);
			goto exit;
		}

		status_probe_ok = probe_switch_status(socket_fd, server_ip,
			last_ack, sizeof(last_ack));
		if (status_probe_ok)
		{
			snprintf(switch_status, sizeof(switch_status), "%s", last_ack);
			rx_count++;
			snprintf(last_ack, sizeof(last_ack), "ESTADO RECEBIDO");
		}
		else
			snprintf(switch_status, sizeof(switch_status), "%s", last_ack);
	}
	v2_session_ready = begin_v2_session(socket_fd, server_ip);
	if (v2_session_ready)
		snprintf(last_ack, sizeof(last_ack), "PROTOCOLO V2 ATIVO");

	clear_app_screens(&settings);
	// draw_app_string(&settings, 10, 10, "Connecting to %s on port %d...", settings.IPString, settings.port);
	gfxFlushBuffers();
	gfxSwapBuffers();

	// Keep the UDP socket bound across discovery and controller packets.
	clear_app_screens(&settings);
	gfxFlushBuffers();
	gfxSwapBuffers();

	// Sleep for 2 seconds
	// svcSleepThread(2000000000LL);

	while (aptMainLoop())
	{
		u32				keys;
		ssize_t			send_result;
		ssize_t			receive_result;
		touchPosition	touch;
		circlePosition	circlePad;
		circlePosition	cstickPad = {0};
		payload			packet_payload_input;
		packet			packet_input;
		packet_v2		packet_input_v2;

		hidScanInput();
		keys = hidKeysHeld();
		hidCircleRead(&circlePad);
		hidTouchRead(&touch);
		if (irrst_initialized)
		{
			irrstScanInput();
			hidCstickRead(&cstickPad);
		}

		/* The stop control uses only the top 18 px, above the Virtual Pad row. */
		if (stop_button_touched(&touch, (keys & KEY_TOUCH) != 0))
		{
			stop_requested = true;
			break;
		}

		packet_payload_input = transform_input_for_switch(
			keys, circlePad, cstickPad, touch,
			(keys & KEY_TOUCH) != 0, irrst_initialized, &settings);

		if (v2_session_ready)
		{
			memset(&packet_input_v2, 0, sizeof(packet_input_v2));
			packet_input_v2.magic_number = MAGIC_NUMBER;
			packet_input_v2.packet_size = sizeof(packet_v2);
			packet_input_v2.version = PADLINK_PROTOCOL_V2;
			packet_input_v2.packet_type = HAS_BUTTONS | HAS_LEFT_ANALOG | HAS_RIGHT_ANALOG;
			packet_input_v2.sequence = v2_sequence++;
			packet_input_v2.payload = packet_payload_input;
			send_result = send_input_v2(socket_fd, server_ip, packet_input_v2);
		}
		else
		{
			packet_input.magic_number = MAGIC_NUMBER;
			packet_input.packet_size = sizeof(packet);
			packet_input.packet_type = HAS_BUTTONS | HAS_LEFT_ANALOG | HAS_RIGHT_ANALOG;
			packet_input.payload = packet_payload_input;
			send_result = send_input(socket_fd, server_ip, packet_input);
		}
		if (send_result == (ssize_t)(v2_session_ready ? sizeof(packet_v2) : sizeof(packet)))
			tx_count++;
		else
			snprintf(last_ack, sizeof(last_ack), "ERRO AO ENVIAR: %d", errno);

		/* Refresh non-input telemetry once per second. */
		if ((frame_counter % 60) == 0)
		{
			wifi_strength = osGetWifiStrength();
			battery_valid = mcuhwc_initialized
				&& R_SUCCEEDED(MCUHWC_GetBatteryLevel(&battery_level));
			brightness_valid = gsplcd_initialized
				&& R_SUCCEEDED(GSPLCD_GetBrightness(
					GSPLCD_SCREEN_TOP, &top_brightness_raw));
		}

		/* Send an occasional Switch-side counter request without blocking input. */
		if (frame_counter > 0 && (frame_counter % 60) == 0)
		{
			if (send_switch_status_query(socket_fd, server_ip) < 0)
				snprintf(last_ack, sizeof(last_ack), "ERRO AO CONSULTAR: %d", errno);
		}

		/*
		 * One nonblocking receive per frame is sufficient: the emulator may
		 * run slower than native VBlank, while UDP queues preserve arriving
		 * datagrams. Avoid repeated SOC IPC calls and sleeps in one frame.
		 */
		receive_result = recvfrom(socket_fd, receive_buffer,
			sizeof(receive_buffer) - 1, MSG_DONTWAIT, NULL, NULL);
		if (receive_result > 0)
		{
			if (v2_session_ready && receive_result == (ssize_t)sizeof(packet_v2_ack))
			{
				packet_v2_ack ack;
				memcpy(&ack, receive_buffer, sizeof(ack));
				if (ack.magic_number == MAGIC_NUMBER
					&& ack.version == PADLINK_PROTOCOL_V2
					&& ack.message_type == PADLINK_V2_ACK_TYPE)
				{
					rx_count++;
					snprintf(last_ack, sizeof(last_ack), "ACK V2 %u RES=%u",
						(unsigned int)ack.sequence, (unsigned int)ack.result);
				}
				else
					snprintf(last_ack, sizeof(last_ack), "ACK V2 INVALIDO");
			}
			else
			{
				receive_buffer[receive_result] = '\0';
				rx_count++;
				if (strncmp(receive_buffer, "PADLINK_STATUS",
					sizeof("PADLINK_STATUS") - 1) == 0)
				{
					snprintf(switch_status, sizeof(switch_status), "%.*s",
						(int)sizeof(switch_status) - 1, receive_buffer);
					status_probe_ok = true;
				}
				else
					snprintf(last_ack, sizeof(last_ack), "%.*s",
						(int)sizeof(last_ack) - 1, receive_buffer);
			}
		}
		else if (receive_result < 0 && errno != EWOULDBLOCK
			&& errno != EAGAIN && errno != EINTR)
			snprintf(last_ack, sizeof(last_ack), "ERRO AO RECEBER: %d", errno);
		else if (receive_result <= 0 && tx_count > 60 && rx_count == 0
			&& (frame_counter % 60) == 0)
			snprintf(last_ack, sizeof(last_ack), "SEM RESPOSTA DO SWITCH");

		if ((frame_counter++ % 15) == 0)
		{
			draw_active_connection_ui(&settings, server_ip, tx_count, rx_count,
				keys, &circlePad, &packet_payload_input, &touch,
				(keys & KEY_TOUCH) != 0, switch_status,
				last_ack, discovery_ok, status_probe_ok,
				irrst_initialized, battery_valid, battery_level,
				wifi_strength, brightness_valid, top_brightness_raw);
			gfxFlushBuffers();
			gfxSwapBuffers();
		}

		if ((keys & KEY_START) && (keys & KEY_SELECT))
			goto exit;

		gspWaitForVBlank();
	}

	if (stop_requested)
	{
		send_release_command(socket_fd, server_ip);
		if (socket_fd >= 0)
		{
			close(socket_fd);
			socket_fd = -1;
		}
		clear_app_screens(&settings);
		draw_app_string(&settings, 10, 10, "TRANSMISSÃO PAUSADA");
		draw_app_string(&settings, 10, 30, "CONTROLE LIBERADO NO SWITCH.");
		draw_app_string(&settings, 10, 50, "VOLTANDO AO MENU...");
		for (u32 stopped_frames = 0;
			stopped_frames < 45 && aptMainLoop(); stopped_frames++)
		{
			u32 stop_keys;
			hidScanInput();
			stop_keys = hidKeysHeld();
			if ((stop_keys & KEY_START) && (stop_keys & KEY_SELECT))
				goto exit;
			gfxFlushBuffers();
			gspWaitForVBlank();
			gfxSwapBuffers();
		}
		goto restart_menu;
	}

	exit:
	if (socket_fd >= 0 && server_ip != NULL)
		send_release_command(socket_fd, server_ip);

// 	packet	packet_input;
// 	packet_input.magic_number = 0;
// 	packet_input.packet_size = sizeof(packet);
// 	packet_input.packet_type = HAS_BUTTONS | HAS_LEFT_ANALOG;
// 	memset(&packet_input.payload, 0, sizeof(payload));
//
// 	send_input(socket_fd, server_ip, packet_input);

	// Shut down only services that were successfully initialised.
	if (socket_fd >= 0)
	{
		close(socket_fd);
		socket_fd = -1;
	}
	if (soc_initialized)
		socExit();
	free(soc_buffer);
	if (fs_initialized)
		fsExit();
	if (gsplcd_initialized)
		gspLcdExit();
	if (mcuhwc_initialized)
		mcuHwcExit();
	if (irrst_initialized)
		irrstExit();

	gfxExit();
	acExit();

	return 0;
}
