#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <malloc.h>
#include <errno.h>
#include <ctype.h>

#include <3ds.h>
#include "drawing.h"
#include "wireless.h"
#include "protocol.h"
#include "settings.h"

// Read and validate the server IPv4 address from the SD card.
// Accept a UTF-8 BOM and surrounding whitespace so files saved by common
// Windows editors do not silently break the static-IP fallback.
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
	char		last_ack[96] = "Waiting for Switch";
	char		receive_buffer[128];

	acInit();
	gfxInitDefault();
	consoleInit(GFX_TOP, NULL);

	gfxSetDoubleBuffering(GFX_TOP, false);
	gfxSetDoubleBuffering(GFX_BOTTOM, false);

	clearScreen();
	drawString(10, 10, "Initialising FS...");
	gfxFlushBuffers();
	gfxSwapBuffers();

	fsInit();
	fs_initialized = 1;

	// Load saved controller preferences and show the native 3DS setup menu
	// before starting the network client.
	padlink_settings_defaults(&settings);
	padlink_settings_load(&settings);
	if (!padlink_menu_run(&settings))
		goto exit;
	padlink_settings_save(&settings);

	clearScreen();
	drawString(10, 10, "Initialising SOC...");
	gfxFlushBuffers();
	gfxSwapBuffers();

	// Initialise SOC only after the user confirms the selected profile.
	soc_buffer = (u32 *)memalign(0x1000, 0x100000);
	if (soc_buffer == NULL || R_FAILED(socInit(soc_buffer, 0x100000)))
	{
		free(soc_buffer);
		soc_buffer = NULL;
		clearScreen();
		drawString(10, 10, "SOC initialisation failed.");
		drawString(10, 30, "Press START + SELECT to exit.");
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
		clearScreen();
		drawString(10, 10, "Waiting for WiFi connection...");
		drawString(10, 20, "Ensure you are in range of an access point,");
		drawString(10, 30, "and that wireless communications are enabled.");
		drawString(10, 50, "You can alternatively press Start and Select to exit.");

		u32 keys = hidKeysHeld();
		if ((keys & KEY_START) && (keys & KEY_SELECT))
			goto exit;

		gfxFlushBuffers();
		gspWaitForVBlank();
		gfxSwapBuffers();
	}

	clearScreen();
	drawString(10, 10, "Reading settings...");
	gfxFlushBuffers();
	gfxSwapBuffers();

	server_ip = discover_server_ip();
	if (server_ip == NULL)
		server_ip = readSettings();
	if (server_ip == NULL)
	{
		clearScreen();
		drawString(10, 10, "No valid Switch IPv4 address.");
		drawString(10, 20, "Check sdmc:/3ds/padlink.ini.");
		drawString(10, 30, "Use one IPv4 address, e.g. 192.168.0.8.");
		gfxFlushBuffers();
		gfxSwapBuffers();
		svcSleepThread(3000000000LL);
		goto exit;
	}

	clearScreen();
	// drawString(10, 10, "Connecting to %s on port %d...", settings.IPString, settings.port);
	gfxFlushBuffers();
	gfxSwapBuffers();

	// Bind the local client socket to the same UDP port used by the protocol.
	socket_fd = open_socket(PORT);
	if (socket_fd < 0)
	{
		clearScreen();
		drawString(10, 10, "Could not bind UDP port %d.", PORT);
		drawString(10, 30, "Error: %d", errno);
		drawString(10, 50, "Press START + SELECT to exit.");
		gfxFlushBuffers();
		gfxSwapBuffers();
		svcSleepThread(2000000000LL);
		goto exit;
	}

	clearScreen();
	drawString(10, 10, "PADLINK / AZAHAR CLIENT");
	drawString(10, 30, "Switch: %s", server_ip);
	drawString(10, 50, "Waiting for input...");
	drawString(10, 70, "START + SELECT: exit");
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

		receive_result = recvfrom(socket_fd, receive_buffer,
			sizeof(receive_buffer) - 1, MSG_DONTWAIT, NULL, NULL);
		if (receive_result > 0)
		{
			receive_buffer[receive_result] = '\0';
			snprintf(last_ack, sizeof(last_ack), "%.*s",
				(int)sizeof(last_ack) - 1, receive_buffer);
			rx_count++;
		}
		else if (receive_result < 0 && errno != EWOULDBLOCK && errno != EINTR)
		{
			snprintf(last_ack, sizeof(last_ack), "UDP receive error: %d", errno);
		}

		if ((frame_counter++ % 15) == 0)
		{
			clearScreen();
			drawString(8, 8, "PADLINK / AZAHAR CLIENT");
			drawString(8, 28, "Switch: %s", server_ip);
			drawString(8, 44, "TX: %u   RX: %u", (unsigned int)tx_count,
				(unsigned int)rx_count);
			drawString(8, 60, "KEYS: %08X", (unsigned int)keys);
			drawString(8, 76, "LEFT STICK: %d %d", circlePad.dx, circlePad.dy);
			drawString(8, 92, "RIGHT STICK: %d %d",
				packet_payload_input.analog_right_x,
				packet_payload_input.analog_right_y);
			drawString(8, 108, "%s", last_ack);
			drawString(8, 128, "TOUCH RIGHT STICK: %s",
				settings.touchscreen_right_stick ? "ON" : "OFF");
			drawString(8, 144, "Touch center, drag to aim.");
			drawString(8, 164, "START + SELECT: exit");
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
	if (soc_initialized)
		socExit();
	free(soc_buffer);
	if (fs_initialized)
		fsExit();

	gfxExit();
	acExit();

	return 0;
}
