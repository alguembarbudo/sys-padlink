#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <malloc.h>
#include <errno.h>

#include <3ds.h>
#include "drawing.h"
#include "wireless.h"
#include "protocol.h"

// Read and validate the server IPv4 address from the SD card.
static char *readSettings(void)
{
	FILE		*file;
	static char	server_ip[INET_ADDRSTRLEN];
	char		*newline;

	file = fopen("sdmc:/3ds/padlink.ini", "r");
	if (file == NULL)
		return NULL;
	if (fgets(server_ip, sizeof(server_ip), file) == NULL)
	{
		fclose(file);
		return NULL;
	}
	fclose(file);
	newline = strpbrk(server_ip, "\r\n");
	if (newline != NULL)
		*newline = '\0';
	if (inet_pton(AF_INET, server_ip, &(struct in_addr){0}) != 1)
		return NULL;
	return server_ip;
}

int main(void)
{
	char		*server_ip = NULL;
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

	clearScreen();
	drawString(10, 10, "Initialising SOC...");
	gfxFlushBuffers();
	gfxSwapBuffers();

	// Initialise SOC with a page-aligned context buffer.
	{
		u32 *soc_buffer = (u32 *)memalign(0x1000, 0x100000);

		if (soc_buffer == NULL || R_FAILED(socInit(soc_buffer, 0x100000)))
		{
			free(soc_buffer);
			clearScreen();
			drawString(10, 10, "SOC initialisation failed.");
			drawString(10, 30, "Press START + SELECT to exit.");
			gfxFlushBuffers();
			gfxSwapBuffers();
			svcSleepThread(2000000000LL);
			goto exit;
		}
	}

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
		drawString(10, 10, "Server not found.");
		drawString(10, 20, "Set an IPv4 address in sdmc:/3ds/padlink.ini.");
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
		// touchPosition	touch;
		circlePosition	circlePad;
		// circlePosition	cStick;
		payload			packet_payload_input;
		packet			packet_input;

		hidScanInput();
		keys = hidKeysHeld();
		hidCircleRead(&circlePad);

		packet_payload_input = transform_input_for_switch(keys, circlePad);

		packet_input.magic_number = MAGIC_NUMBER;
		packet_input.packet_size = sizeof(packet);
		packet_input.packet_type = HAS_BUTTONS | HAS_LEFT_ANALOG;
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
			snprintf(last_ack, sizeof(last_ack), "%s", receive_buffer);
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
			drawString(8, 76, "PAD: %d %d", circlePad.dx, circlePad.dy);
			drawString(8, 92, "%s", last_ack);
			drawString(8, 112, "START + SELECT: exit");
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

	// Daqui para baixo para tudo e fecha
	SOCU_ShutdownSockets();
	fsExit();

	gfxExit();
	acExit();

	return 0;
}
