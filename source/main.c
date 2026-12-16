#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <poll.h>
#define PADLINK_IDLE_TIMEOUT_MS 3000
#include "protocol.h"
#include "power.h"
#include "utils.h"

#define INNER_HEAP_SIZE 0x80000

//----------------------------------------------------------------------------//
//                      globals                      //
//----------------------------------------------------------------------------//

u32						__nx_applet_type = AppletType_None;
u32						__nx_fs_num_sessions = 1;

// Hiddbg availability is independent from the UDP server.
bool					init_flag = 0;
bool					hiddbg_initialized = false;
bool					work_buffer_attached = false;
bool					virtual_device_ready = false;
bool					socket_service_initialized = false;
Result					hiddbg_setup_result = 0;

// Work memory
u8						*workmem = NULL;
size_t 					workmem_size = 0x1000;

// Controller session and handle
HiddbgHdlsSessionId		session_id = {0};
HiddbgHdlsHandle		controller_handle = {0};

// Controller type and state
HidDeviceType			controller_initialized_type = HidDeviceType_FullKey3;
HiddbgHdlsState			controller_state = {0};

// Controller device information
HiddbgHdlsDeviceInfo	controller_device =
{
	.deviceType			= HidDeviceType_FullKey3, 			// Pro Controller
	.npadInterfaceType	= HidNpadInterfaceType_Bluetooth,
	.singleColorBody	= RGBA8_MAXALPHA(255, 255, 255),
	.singleColorButtons	= RGBA8_MAXALPHA(0, 0, 0),
	.colorLeftGrip		= RGBA8_MAXALPHA(230, 255, 0),
	.colorRightGrip		= RGBA8_MAXALPHA(0, 40, 20),
	.pad				= {0}
};

// Socket
int								socket_fd = -1;
struct sockaddr_in				servaddr;
struct sockaddr_in				cliaddr;
static socklen_t				cliaddr_len;
static int					udp_last_discovery_send;
static int					udp_last_discovery_errno;
static u32					udp_datagrams_received;
static u32					udp_input_packets_received;
static u32					udp_input_acks_sent;
static u32					udp_bad_packets_received;
static u32					udp_last_datagram_size;
static int					udp_last_ack_result;
static Result				udp_last_apply_result;
static int					udp_last_ack_errno;
static bool v2_sequence_initialized = false;
static u16 v2_last_sequence = 0;
static u64 last_input_ticks = 0;
static Result sm_init_result = 0;
static Result setsys_init_result = 0;
static bool sm_service_initialized = false;
static Result hiddbg_init_result = 0;
static Result socket_init_result = 0;
#ifdef DEBUG
static Result debug_fs_init_result = 0;
static Result debug_sd_mount_result = 0;
#endif
static const SocketInitConfig	sockInitConf =
{
	.udp_tx_buf_size = 0x2600,
	.udp_rx_buf_size = 0xA700,
	.sb_efficiency = 2,
	.num_bsd_sessions = 3,
	.bsd_service_type = BsdServiceType_User
};

// File
#ifdef DEBUG
FILE		*arq;
#else
FILE		*arq = NULL;
#endif

//----------------------------------------------------------------------------//
//                     functions                     //
//----------------------------------------------------------------------------//

static void send_diagnostic_reply(const char *message)
{
	ssize_t sent;
	int send_errno;

	if (cliaddr_len == 0)
		cliaddr_len = sizeof(cliaddr);
	sent = sendto(socket_fd, message, strlen(message), 0,
		(struct sockaddr *)&cliaddr, cliaddr_len);
	send_errno = sent < 0 ? errno : 0;
	print_to_file(arq, "send diagnostic reply: bytes=%ld errno=%d\n",
		(long)sent, send_errno);
}

static void send_input_ack(const char *message)
{
	ssize_t result;

	if (cliaddr_len == 0)
		cliaddr_len = sizeof(cliaddr);
	result = sendto(socket_fd, message, strlen(message), 0,
		(struct sockaddr *)&cliaddr, cliaddr_len);
	udp_last_ack_result = (int)result;
	udp_last_ack_errno = result < 0 ? errno : 0;
	print_to_file(arq, "send legacy ACK: bytes=%ld errno=%d\n",
		(long)result, udp_last_ack_errno);
	if (result >= 0)
		udp_input_acks_sent++;
}

static void send_packet_v2_ack(u16 sequence, u16 result)
{
    packet_v2_ack ack = {0};
    ssize_t sent;
    ack.magic_number = MAGIC_NUMBER;
    ack.version = PADLINK_PROTOCOL_V2;
    ack.message_type = PADLINK_V2_ACK_TYPE;
    ack.sequence = sequence;
    ack.result = result;
    sent = sendto(socket_fd, &ack, sizeof(ack), 0,
        (struct sockaddr *)&cliaddr, cliaddr_len);
    udp_last_ack_result = (int)sent;
    udp_last_ack_errno = sent < 0 ? errno : 0;
    print_to_file(arq, "send V2 ACK seq=%u: bytes=%ld errno=%d\n",
        (unsigned int)sequence, (long)sent, udp_last_ack_errno);
    if (sent >= 0)
        udp_input_acks_sent++;
}

static void send_switch_status_reply(void)
{
	bool attached = false;
	Result attached_rc = hiddbg_setup_result;
	char response[160];

	if (virtual_device_ready)
		attached_rc = hiddbgIsHdlsVirtualDeviceAttached(
			session_id, controller_handle, &attached);
	snprintf(response, sizeof(response),
		"PADLINK_STATUS r=%lu i=%lu b=%lu a=%lu at=%u wb=%u hd=%u hr=%08X",
		(unsigned long)udp_datagrams_received,
		(unsigned long)udp_input_packets_received,
		(unsigned long)udp_bad_packets_received,
		(unsigned long)udp_input_acks_sent,
		attached ? 1U : 0U,
		work_buffer_attached ? 1U : 0U,
		virtual_device_ready ? 1U : 0U,
		(unsigned int)attached_rc);
	send_diagnostic_reply(response);
}


/*
 * Diagnostic commands are text datagrams reserved for direct PC-to-Switch
 * testing. They do not change the normal 25-byte 3DS input protocol.
 */
static bool handle_diagnostic_command(const u8 *data, ssize_t size)
{
	packet test_state = {0};
	bool attached = false;
	Result attached_rc;
	Result state_rc;
	char response[128];

	if (size == (ssize_t)(sizeof("PADLINK_V2_HELLO") - 1)
		&& memcmp(data, "PADLINK_V2_HELLO",
			sizeof("PADLINK_V2_HELLO") - 1) == 0)
	{
		v2_sequence_initialized = false;
		v2_last_sequence = 0;
		send_diagnostic_reply("PADLINK_V2_READY");
		return true;
	}

	if (size == (ssize_t)(sizeof("PADLINK_STATUS") - 1)
		&& memcmp(data, "PADLINK_STATUS", sizeof("PADLINK_STATUS") - 1) == 0)
	{
		send_switch_status_reply();
		return true;
	}

	if (size == (ssize_t)(sizeof("PADLINK_TEST_B") - 1)
		&& memcmp(data, "PADLINK_TEST_B", sizeof("PADLINK_TEST_B") - 1) == 0)
	{
		if (!virtual_device_ready)
		{
			state_rc = attach_virtual_controller();
			if (R_FAILED(state_rc))
			{
				snprintf(response, sizeof(response),
					"PADLINK_TEST_B attached=0 set_rc=0x%08X",
					(unsigned int)state_rc);
				send_diagnostic_reply(response);
				return true;
			}
		}
		attached_rc = hiddbgIsHdlsVirtualDeviceAttached(
			session_id, controller_handle, &attached);
		test_state.magic_number = MAGIC_NUMBER;
		test_state.packet_size = sizeof(packet);
		test_state.packet_type = HAS_BUTTONS;
		test_state.payload.keys = HidNpadButton_B;
		state_rc = apply_device_state(sizeof(packet), test_state);
		if (R_SUCCEEDED(state_rc))
			last_input_ticks = armGetSystemTick();
		snprintf(response, sizeof(response),
			"PADLINK_TEST_B attached=%u attach_rc=0x%08X set_rc=0x%08X",
			attached ? 1U : 0U, (unsigned int)attached_rc,
			(unsigned int)state_rc);
		send_diagnostic_reply(response);
		return true;
	}

	if (size == (ssize_t)(sizeof("PADLINK_RELEASE") - 1)
		&& memcmp(data, "PADLINK_RELEASE", sizeof("PADLINK_RELEASE") - 1) == 0)
	{
		state_rc = release_virtual_controller();
		last_input_ticks = 0;
		snprintf(response, sizeof(response),
			"PADLINK_RELEASE set_rc=0x%08X", (unsigned int)state_rc);
		send_diagnostic_reply(response);
		return true;
	}

	return false;
}

void __libnx_initheap(void)
{
	static u8 inner_heap[INNER_HEAP_SIZE];
	extern void *fake_heap_start;
	extern void *fake_heap_end;

	fake_heap_start = inner_heap;
	fake_heap_end = inner_heap + sizeof(inner_heap);
}

void __appInit(void)
{
	Result rc;

	/*
	 * Keep network startup independent from optional controller services.
	 * A HID/Hiddbg failure must not prevent the UDP diagnostic server from
	 * coming up, so record failures instead of aborting in __appInit().
	 */
	sm_init_result = smInitialize();
	sm_service_initialized = R_SUCCEEDED(sm_init_result);

	/* Start BSD/socket service before attempting virtual-controller setup. */
	socket_init_result = socketInitialize(&sockInitConf);
	socket_service_initialized = R_SUCCEEDED(socket_init_result);

	setsys_init_result = setsysInitialize();
	if (R_SUCCEEDED(setsys_init_result))
	{
		SetSysFirmwareVersion fw;
		rc = setsysGetFirmwareVersion(&fw);
		if (R_SUCCEEDED(rc))
			hosversionSet(MAKEHOSVERSION(fw.major, fw.minor, fw.micro));
		setsysExit();
	}

	/* Hiddbg is used directly for the virtual controller. The sysmodule
	 * does not need a foreground HID session across sleep transitions. */
	hiddbg_init_result = hiddbgInitialize();
	hiddbg_initialized = R_SUCCEEDED(hiddbg_init_result);
	hiddbg_setup_result = hiddbg_init_result;
	if (hiddbg_initialized)
	{
		workmem = aligned_alloc(0x1000, workmem_size);
		if (workmem)
			init_flag = 1;
		else
			hiddbg_setup_result = 1;
	}

#ifdef DEBUG
	debug_fs_init_result = fsInitialize();
	if (R_SUCCEEDED(debug_fs_init_result))
		debug_sd_mount_result = fsdevMountSdmc();
#endif

	/* Register with PSC while service-manager initialization is active. */
	power_init();
	if (sm_service_initialized)
		smExit();
}

void __appExit(void)
{
	power_exit();
	if (virtual_device_ready)
	{
		hiddbgDetachHdlsVirtualDevice(controller_handle);
		virtual_device_ready = false;
	}
	if (work_buffer_attached)
	{
		hiddbgReleaseHdlsWorkBuffer(session_id);
		work_buffer_attached = false;
	}
	if (hiddbg_initialized)
		hiddbgExit();
	if (socket_service_initialized)
		socketExit();

#ifdef DEBUG
	fsdevUnmountAll();
	fsExit();
#endif

	free(workmem);
	workmem = NULL;
	init_flag = 0;
}

int main(int argc, char *argv[])
{
	int init_result;
	u64 next_recovery_ns = 0;

#ifdef DEBUG
	arq = fopen("sdmc:/sys-padlink-debug.log", "w");
	if (arq != NULL)
	{
		fprintf(arq, "Sys-PadLink startup diagnostics\n");
		fprintf(arq, "smInitialize=0x%08X initialized=%u\n",
			(unsigned int)sm_init_result, sm_service_initialized ? 1U : 0U);
		fprintf(arq, "socketInitialize=0x%08X initialized=%u\n",
			(unsigned int)socket_init_result, socket_service_initialized ? 1U : 0U);
		fprintf(arq, "setsysInitialize=0x%08X\n", (unsigned int)setsys_init_result);
		fprintf(arq, "hiddbgInitialize=0x%08X initialized=%u\n",
			(unsigned int)hiddbg_init_result, hiddbg_initialized ? 1U : 0U);
		fprintf(arq, "fsInitialize=0x%08X sdmcMount=0x%08X\n",
			(unsigned int)debug_fs_init_result, (unsigned int)debug_sd_mount_result);
		fprintf(arq, "init_flag=%u workmem=%s hiddbg=%u socket=%u\n",
			(unsigned int)init_flag, workmem != NULL ? "allocated" : "NULL",
			hiddbg_initialized ? 1U : 0U,
			socket_service_initialized ? 1U : 0U);
		fflush(arq);
	}
#endif

	/* PSC improves sleep/wake handling, but it must not gate UDP discovery.
	 * The network server remains useful when PSC registration is unavailable. */
	if (!power_is_ready())
	{
#ifdef DEBUG
		if (arq != NULL)
		{
			fprintf(arq, "WARN: PSC registration unavailable; continuing with UDP.\n");
			fflush(arq);
		}
#endif
	}
	/* Start UDP diagnostics even when Hiddbg/work-buffer setup failed. */
	init_result = init_all();
	if (init_result != 0)
	{
#ifdef DEBUG
		if (arq != NULL)
		{
			fprintf(arq, "ABORT: init_all failed, result=%d\n", init_result);
			fclose(arq);
			arq = NULL;
		}
#endif
		return (1);
	}

#ifdef DEBUG
	if (arq != NULL)
	{
		fprintf(arq, "READY: UDP socket bound to port %u, fd=%d\n",
			(unsigned int)PORT, socket_fd);
		fflush(arq);
	}
#endif

	while (1)
	{
		ssize_t			n;
		u8				receive_buffer[64];
		packet			new_device_state;

		struct pollfd socket_poll;
		int poll_result;
		u64 now_ns;

		/* PSC is serviced before networking; while asleep it waits for PSC. */
		power_process_event();
		if (power_take_resume_request())
		{
			power_prepare_resume();
			next_recovery_ns = 0;
		}
		/* Only recover the UDP socket after wake. Controller creation is lazy. */
		if (socket_fd < 0)
		{
			now_ns = armTicksToNs(armGetSystemTick());
			if (now_ns >= next_recovery_ns)
			{
				power_try_recover();
				next_recovery_ns = now_ns + 2000000000ULL;
			}
		}

		/* Check the input lease even while unrelated or malformed UDP
		 * datagrams keep poll() from timing out. */
		if ((virtual_device_ready || work_buffer_attached) && last_input_ticks != 0)
		{
			now_ns = armTicksToNs(armGetSystemTick() - last_input_ticks);
			if (now_ns >= (u64)PADLINK_IDLE_TIMEOUT_MS * 1000000ULL)
			{
				Result idle_rc = release_virtual_controller();
				if (R_SUCCEEDED(idle_rc))
					last_input_ticks = 0;
				else
					last_input_ticks = armGetSystemTick();
				print_to_file(arq, "idle disconnect: rc=0x%08X\n", (unsigned int)idle_rc);
			}
		}
		socket_poll.fd = socket_fd;
		socket_poll.events = POLLIN;
		socket_poll.revents = 0;
		poll_result = poll(&socket_poll, socket_fd >= 0 ? 1 : 0, 100);
		if (poll_result < 0)
		{
			if (errno == EINTR)
				continue ;
#ifdef DEBUG
			if (arq != NULL)
			{
				fprintf(arq, "poll failed errno=%d; recreating UDP socket\n", errno);
				fflush(arq);
			}
#endif
			power_drop_socket();
			next_recovery_ns = 0;
			continue ;
		}
		if (poll_result == 0)
			continue ;
		if (socket_poll.revents & (POLLERR | POLLHUP | POLLNVAL))
		{
			power_drop_socket();
			next_recovery_ns = 0;
			continue ;
		}
		if ((socket_poll.revents & POLLIN) == 0)
			continue ;
		cliaddr_len = sizeof(cliaddr);
		n = recvfrom(socket_fd, receive_buffer, sizeof(receive_buffer), MSG_DONTWAIT,
			(struct sockaddr *)&cliaddr, &cliaddr_len);
		if (n < 0)
		{
			if (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK)
				continue ;
#ifdef DEBUG
			if (arq != NULL)
			{
				fprintf(arq, "recvfrom failed errno=%d; recreating UDP socket\n", errno);
				fflush(arq);
			}
#endif
			power_drop_socket();
			next_recovery_ns = 0;
			continue ;
		}
		if (n == 0)
			continue ;
		udp_datagrams_received++;
#ifdef DEBUG
		if (arq != NULL && udp_datagrams_received <= 40)
		{
			char peer_ip[INET_ADDRSTRLEN] = "unknown";
			inet_ntop(AF_INET, &cliaddr.sin_addr, peer_ip, sizeof(peer_ip));
			fprintf(arq, "RX #%lu size=%ld from=%s:%u\n",
				(unsigned long)udp_datagrams_received, (long)n, peer_ip,
				(unsigned int)ntohs(cliaddr.sin_port));
			fflush(arq);
		}
#endif

		if (handle_diagnostic_command(receive_buffer, n))
			continue ;

		if (n == (ssize_t)sizeof(packet_v2))
		{
			packet_v2 state = {0};
			s16 sequence_delta;
			int apply_result;

			memcpy(&state, receive_buffer, sizeof(state));
			udp_last_datagram_size = (u32)n;

			if (state.magic_number != MAGIC_NUMBER
				|| state.packet_size != (u16)sizeof(packet_v2)
				|| state.version != PADLINK_PROTOCOL_V2)
			{
				udp_bad_packets_received++;
				send_packet_v2_ack(state.sequence, PADLINK_V2_ERROR);
				continue ;
			}

			sequence_delta = (s16)(state.sequence - v2_last_sequence);
			if (v2_sequence_initialized && sequence_delta <= 0)
			{
				send_packet_v2_ack(state.sequence, PADLINK_V2_STALE);
				continue ;
			}

			udp_input_packets_received++;
			/* Arm the lease even if Hiddbg fails while applying this packet;
			 * otherwise a partially attached controller could remain forever. */
			last_input_ticks = armGetSystemTick();
			apply_result = (int)apply_device_state_v2((int)n, state);
			udp_last_apply_result = (Result)apply_result;

			if (apply_result != 0)
			{
				send_packet_v2_ack(state.sequence, PADLINK_V2_ERROR);
				continue ;
			}

			v2_last_sequence = state.sequence;
			v2_sequence_initialized = true;
			send_packet_v2_ack(state.sequence, PADLINK_V2_OK);
			svcSleepThread(5 * 1000000L);
			continue ;
		}

		if (n == (ssize_t)(sizeof("DISCOVER_SERVER") - 1)
			&& memcmp(receive_buffer, "DISCOVER_SERVER", sizeof("DISCOVER_SERVER") - 1) == 0)
		{
			char discovery_response[128];
			int response_size;
			ssize_t sent;
			bool attached = false;
			Result attached_rc;

			attached_rc = hiddbg_setup_result;
			if (virtual_device_ready)
				attached_rc = hiddbgIsHdlsVirtualDeviceAttached(
					session_id, controller_handle, &attached);
			response_size = snprintf(discovery_response, sizeof(discovery_response),
				"Sinal recebido! r=%lu i=%lu b=%lu a=%lu p=%u at=%u arc=%08X",
				(unsigned long)udp_datagrams_received,
				(unsigned long)udp_input_packets_received,
				(unsigned long)udp_bad_packets_received,
				(unsigned long)udp_input_acks_sent,
				(unsigned int)ntohs(cliaddr.sin_port),
				attached ? 1U : 0U, (unsigned int)attached_rc);
			sent = sendto(socket_fd, discovery_response, (size_t)response_size, 0,
				(struct sockaddr *)&cliaddr, cliaddr_len);
			udp_last_discovery_send = (int)sent;
			udp_last_discovery_errno = sent < 0 ? errno : 0;
			print_to_file(arq, "discovery response: bytes=%ld errno=%d peer_port=%u\n",
				(long)sent, udp_last_discovery_errno,
				(unsigned int)ntohs(cliaddr.sin_port));
			/* A second reply tests Switch-to-3DS delivery independently of input. */
			if (sent >= 0)
				send_switch_status_reply();
			continue ;
		}

		if (n != (ssize_t)sizeof(packet))
		{
			char response[96];

			udp_bad_packets_received++;
			udp_last_datagram_size = (u32)n;
			snprintf(response, sizeof(response),
				"PADLINK_BAD_PACKET size=%ld", (long)n);
			send_diagnostic_reply(response);
			continue ;
		}
		udp_input_packets_received++;
		udp_last_datagram_size = (u32)n;
		memcpy(&new_device_state, receive_buffer, sizeof(packet));

		// if (new_device_state.magic_number != MAGIC_NUMBER)
		// 	print_to_file(arq, "magic number error - %d\n", new_device_state.magic_number);
		// else if (new_device_state.packet_size != n)
		// 	print_to_file(arq, "invalid packet_size - %d\n", new_device_state.packet_size);
		// else
		// {
		// 	print_to_file(arq, "keys: %d\n", new_device_state.payload.keys);
		// 	print_to_file(arq, "analog right: %d %d \n",
		// 		new_device_state.payload.analog_right_x, new_device_state.payload.analog_right_y
		// 	);
		// 	print_to_file(arq, "analog left : %d %d \n",
		// 		new_device_state.payload.analog_left_x, new_device_state.payload.analog_left_y
		// 	);
		// 	print_to_file(arq, "A: %d - B: %d - X: %d - Y: %d\n",
		// 		(new_device_state.payload.keys & HidDebugPadButton_A) > 0,
		// 		(new_device_state.payload.keys & HidDebugPadButton_B) > 0,
		// 		(new_device_state.payload.keys & HidDebugPadButton_X) > 0,
		// 		(new_device_state.payload.keys & HidDebugPadButton_Y) > 0
		// 	);
		// }

		{
			int apply_result;
			char response[128];

			if (new_device_state.magic_number == MAGIC_NUMBER
				&& new_device_state.packet_size == (u16)n)
				last_input_ticks = armGetSystemTick();
			apply_result = (int)apply_device_state((int)n, new_device_state);
			udp_last_apply_result = (Result)apply_result;
			snprintf(response, sizeof(response),
				"PADLINK_INPUT rc=0x%08X keys=0x%08X",
				(unsigned int)apply_result,
				(unsigned int)new_device_state.payload.keys);
			send_input_ack(response);
			if (apply_result != 0)
				continue ;
		}


		// if (new_device_state == HidDebugPadButton_A)
		// {
			// controller_state.buttons = HidDebugPadButton_B;
			// hiddbgSetHdlsState(controller_handle, &controller_state);
			// svcSleepThread(20 * 1000000);
			// controller_state.buttons = 0;
			// hiddbgSetHdlsState(controller_handle, &controller_state);
			// svcSleepThread(20 * 1000000);
			// controller_state.buttons = HidDebugPadButton_A;
			// hiddbgSetHdlsState(controller_handle, &controller_state);
			// svcSleepThread(20 * 1000000);
			// controller_state.buttons = 0;
			// hiddbgSetHdlsState(controller_handle, &controller_state);
		// }
		// else if (new_device_state == 'b')
		// 	break ;

		// break ;

		svcSleepThread(5 * 1e+6L);
	}

	finalize();

#ifdef DEBUG
	if (arq != NULL)
	{
		fprintf(arq, "Sys-PadLink main loop exited.\n");
		fclose(arq);
		arq = NULL;
	}
#endif

	return (0);
}
