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
				palette->shadow.r, palette->shadow.g, palette->shadow.b, "STATUS DISPLAY");
			drawStringScreenColor(screens[i], 12, 80,
				palette->muted.r, palette->muted.g, palette->muted.b,
				palette->shadow.r, palette->shadow.g, palette->shadow.b,
				"MENU ON %s SCREEN",
				settings->menu_display == PADLINK_MENU_DISPLAY_TOP ? "TOP" : "BOTTOM");
			drawStringScreenColor(screens[i], 12, 120,
				palette->muted.r, palette->muted.g, palette->muted.b,
				palette->shadow.r, palette->shadow.g, palette->shadow.b,
				"BLACKOUT UNUSED: OFF");
		}
	}
}

static void draw_app_string_color(const padlink_settings_t *settings,
	int x, int y, const padlink_color_t *color, const char *format, ...)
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
				color->r, color->g, color->b,
				palette->shadow.r, palette->shadow.g, palette->shadow.b,
				"%s", line);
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

int main(void)
{
	char		*server_ip = NULL;
	padlink_settings_t settings;
	u32		*soc_buffer = NULL;
	int		fs_initialized = 0;
	int		soc_initialized = 0;
	u32		frame_counter = 0;
	u32		tx_count = 0;
	u32		rx_count = 0;
	char		last_ack[96] = "Waiting for input ACK";
	char		switch_status[128] = "STATUS: NOT QUERIED";
	char		receive_buffer[128];
	bool		status_probe_ok = false;
	bool		discovery_ok = false;

	padlink_settings_defaults(&settings);
	socket_fd = -1;
	acInit();
	gfxInitDefault();
	/* Keep both LCD framebuffers in the 3-byte BGR8 format expected by drawing.c. */

	/* Render into hidden framebuffers; present complete frames at VBlank. */
	gfxSetDoubleBuffering(GFX_TOP, true);
	gfxSetDoubleBuffering(GFX_BOTTOM, true);

	clear_app_screens(&settings);
	draw_app_string(&settings, 10, 10, "Initialising FS...");
	gfxFlushBuffers();
	gfxSwapBuffers();

	fsInit();
	fs_initialized = 1;

	// Load saved controller preferences and show the native 3DS setup menu
	// before starting the network client.
	padlink_settings_load(&settings);
	if (!padlink_menu_run(&settings))
		goto exit;
	padlink_settings_save(&settings);

	clear_app_screens(&settings);
	draw_app_string(&settings, 10, 10, "Initialising SOC...");
	gfxFlushBuffers();
	gfxSwapBuffers();

	// Initialise SOC only after the user confirms the selected profile.
	soc_buffer = (u32 *)memalign(0x1000, 0x100000);
	if (soc_buffer == NULL || R_FAILED(socInit(soc_buffer, 0x100000)))
	{
		free(soc_buffer);
		soc_buffer = NULL;
		clear_app_screens(&settings);
		draw_app_string(&settings, 10, 10, "SOC initialisation failed.");
		draw_app_string(&settings, 10, 30, "Press START + SELECT to exit.");
		gfxFlushBuffers();
		gfxSwapBuffers();
		svcSleepThread(2000000000LL);
		goto exit;
	}
	soc_initialized = 1;

	while (aptMainLoop()) /* Wait for WiFi; break when WiFiStatus is truthy */
	{
		u32 wifiStatus = 0;
		ACU_GetWifiStatus(&wifiStatus);
		if (wifiStatus)
			break;

		hidScanInput();
		clear_app_screens(&settings);
		draw_app_string(&settings, 10, 10, "Waiting for WiFi connection...");
		draw_app_string(&settings, 10, 20, "Ensure you are in range of an access point,");
		draw_app_string(&settings, 10, 30, "and that wireless communications are enabled.");
		draw_app_string(&settings, 10, 50, "You can alternatively press Start and Select to exit.");

		u32 keys = hidKeysHeld();
		if ((keys & KEY_START) && (keys & KEY_SELECT))
			goto exit;

		gfxFlushBuffers();
		gspWaitForVBlank();
		gfxSwapBuffers();
	}

	clear_app_screens(&settings);
	draw_app_string(&settings, 10, 10, "Reading settings...");
	gfxFlushBuffers();
	gfxSwapBuffers();

	socket_fd = open_socket(PORT);
	if (socket_fd < 0)
	{
		clear_app_screens(&settings);
		draw_app_string(&settings, 10, 10, "Could not bind UDP port %d.", PORT);
		draw_app_string(&settings, 10, 30, "Error: %d", errno);
		draw_app_string(&settings, 10, 50, "Press START + SELECT to exit.");
		gfxFlushBuffers();
		gfxSwapBuffers();
		svcSleepThread(2000000000LL);
		goto exit;
	}

	server_ip = discover_server_ip(socket_fd, switch_status,
		sizeof(switch_status));
	discovery_ok = server_ip != NULL;
	if (server_ip == NULL)
		server_ip = readSettings();

	if (server_ip == NULL)
	{
		clear_app_screens(&settings);
		draw_app_string(&settings, 10, 10, "No valid Switch IPv4 address.");
		draw_app_string(&settings, 10, 20, "Check sdmc:/3ds/padlink.ini.");
		draw_app_string(&settings, 10, 30, "Use one IPv4 address, e.g. 192.168.0.8.");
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
		snprintf(last_ack, sizeof(last_ack), "Initial status received");
	}

	clear_app_screens(&settings);
	// draw_app_string(&settings, 10, 10, "Connecting to %s on port %d...", settings.IPString, settings.port);
	gfxFlushBuffers();
	gfxSwapBuffers();

	// Keep the UDP socket bound across discovery and controller packets.
	clear_app_screens(&settings);
	draw_app_string(&settings, 10, 10, "PADLINK / AZAHAR CLIENT");
	draw_app_string(&settings, 10, 30, "Switch: %s", server_ip);
	draw_app_string(&settings, 10, 50, "Waiting for input...");
	draw_app_string(&settings, 10, 70, "START + SELECT: exit");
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
		payload			packet_payload_input;
		packet			packet_input;

		hidScanInput();
		keys = hidKeysHeld();
		hidCircleRead(&circlePad);
		hidTouchRead(&touch);

		packet_payload_input = transform_input_for_switch(
			keys, circlePad, touch,
			(keys & KEY_TOUCH) != 0, &settings);

		packet_input.magic_number = MAGIC_NUMBER;
		packet_input.packet_size = sizeof(packet);
		packet_input.packet_type = HAS_BUTTONS | HAS_LEFT_ANALOG | HAS_RIGHT_ANALOG;
		packet_input.payload = packet_payload_input;

		send_result = send_input(socket_fd, server_ip, packet_input);
		if (send_result == (ssize_t)sizeof(packet_input))
		{
			tx_count++;
		}
		else
		{
			snprintf(last_ack, sizeof(last_ack), "UDP send error: %d", errno);
		}

		/* Send an occasional Switch-side counter request without blocking input. */
		if (frame_counter > 0 && (frame_counter % 60) == 0)
		{
			if (send_switch_status_query(socket_fd, server_ip) < 0)
				snprintf(last_ack, sizeof(last_ack), "STATUS SEND ERROR %d", errno);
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
		else if (receive_result < 0 && errno != EWOULDBLOCK
			&& errno != EAGAIN && errno != EINTR)
			snprintf(last_ack, sizeof(last_ack), "UDP receive error: %d", errno);
		else if (receive_result <= 0 && tx_count > 60 && rx_count == 0
			&& (frame_counter % 60) == 0)
			snprintf(last_ack, sizeof(last_ack), "No ACK: recvfrom timed out");

		if ((frame_counter++ % 15) == 0)
		{
			clear_app_screens(&settings);
			draw_app_string(&settings, 8, 8, "PADLINK / AZAHAR CLIENT");
			draw_app_string(&settings, 8, 28, "Switch: %s", server_ip);
			draw_app_string(&settings, 8, 44, "TX: %u   RX: %u", (unsigned int)tx_count,
				(unsigned int)rx_count);
			draw_app_string(&settings, 8, 60, "KEYS: %08X", (unsigned int)keys);
			draw_app_string(&settings, 8, 76, "LEFT STICK: %d %d", circlePad.dx, circlePad.dy);
			draw_app_string(&settings, 8, 92, "RIGHT STICK: %d %d",
				packet_payload_input.analog_right_x,
				packet_payload_input.analog_right_y);
			draw_app_string_color(&settings, 8, 108,
				discovery_ok ? &padlink_theme_get(settings.theme)->positive
					: &padlink_theme_get(settings.theme)->muted,
				"DISCOVERY: %s", discovery_ok ? "REPLY OK" : "NO REPLY");
			draw_app_string_color(&settings, 8, 124,
				status_probe_ok ? &padlink_theme_get(settings.theme)->positive
					: &padlink_theme_get(settings.theme)->muted,
				"STATUS QUERY: %s", status_probe_ok ? "REPLY OK" : "NO REPLY");
			draw_app_string(&settings, 8, 140, "SW: %.35s", switch_status);
			draw_app_string(&settings, 8, 156, "%.35s",
				strlen(switch_status) > 35 ? switch_status + 35 : "");
			draw_app_string(&settings, 8, 172, "%.35s",
				strlen(switch_status) > 70 ? switch_status + 70 : "");
			draw_app_string(&settings, 8, 188, "ACK: %.30s", last_ack);
			draw_app_string(&settings, 8, 204, "TOUCH STICK: %s",
				settings.touchscreen_right_stick ? "ON" : "OFF");
			draw_app_string(&settings, 8, 220, "START + SELECT: exit");
			gfxFlushBuffers();
			gfxSwapBuffers();
		}

		if ((keys & KEY_START) && (keys & KEY_SELECT))
			break ;

		gspWaitForVBlank();
	}

	exit:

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

	gfxExit();
	acExit();

	return 0;
}
