#include <string.h>
#include "protocol.h"
#include "utils.h"

Result	init_all(void)
{
	Result rc_bind = 0;
	int socket_errno = 0;

	print_to_file(arq, "init_all: UDP service initialized=%u\n",
		socket_service_initialized ? 1U : 0U);
	if (!socket_service_initialized)
		return (1);

	/* Bind UDP before attempting virtual-controller setup. */
	servaddr.sin_family = AF_INET;
	servaddr.sin_addr.s_addr = INADDR_ANY;
	servaddr.sin_port = htons(PORT);

	socket_fd = socket(AF_INET, SOCK_DGRAM, 0);
	if (socket_fd == -1)
	{
		socket_errno = errno;
		print_to_file(arq, "socket failed errno=%d\n", socket_errno);
		return (1);
	}

	rc_bind = bind(socket_fd, (struct sockaddr *)&servaddr, sizeof(servaddr));
	if (rc_bind != 0)
		socket_errno = errno;
	print_to_file(arq, "bind UDP %u: rc=%d errno=%d\n",
		(unsigned int)PORT, rc_bind, socket_errno);
	if (rc_bind != 0)
	{
		close(socket_fd);
		socket_fd = -1;
		return (1);
	}

	print_to_file(arq, "UDP server ready on port %u\n", (unsigned int)PORT);
	if (!hiddbg_initialized || workmem == NULL)
	{
		if (hiddbg_setup_result == 0)
			hiddbg_setup_result = 1;
		print_to_file(arq, "Hiddbg unavailable; UDP diagnostics continue, rc=0x%08X\n",
			(unsigned int)hiddbg_setup_result);
		return (0);
	}

	/* UDP remains available without creating the virtual controller at boot. */
	print_to_file(arq, "Hiddbg available; virtual controller will attach on demand\n");
	return (0);
}

Result attach_virtual_controller(void)
{
	Result rc;
	if (virtual_device_ready)
		return (0);
	if (!hiddbg_initialized || workmem == NULL)
	{
		if (hiddbg_setup_result == 0)
			hiddbg_setup_result = 1;
		return (hiddbg_setup_result);
	}
	if (!work_buffer_attached)
	{
		rc = hiddbgAttachHdlsWorkBuffer(&session_id, workmem, workmem_size);
		print_to_file(arq, "hiddbgAttachHdlsWorkBuffer: 0x%08X\n", (unsigned int)rc);
		if (R_FAILED(rc))
		{
			hiddbg_setup_result = rc;
			return (rc);
		}
		work_buffer_attached = true;
	}
	memset(&controller_state, 0, sizeof(controller_state));
	controller_state.battery_level = 4;
	rc = hiddbgAttachHdlsVirtualDevice(&controller_handle, &controller_device);
	print_to_file(arq, "hiddbgAttachHdlsVirtualDevice: 0x%08X\n", (unsigned int)rc);
	if (R_FAILED(rc))
	{
		Result cleanup_rc;
		hiddbg_setup_result = rc;
		cleanup_rc = hiddbgReleaseHdlsWorkBuffer(session_id);
		if (R_SUCCEEDED(cleanup_rc))
			work_buffer_attached = false;
		else
			print_to_file(arq, "work buffer cleanup failed: 0x%08X\n", (unsigned int)cleanup_rc);
		return (rc);
	}
	virtual_device_ready = true;
	hiddbg_setup_result = 0;
	print_to_file(arq, "virtual controller attached on demand\n");
	return (0);
}

Result release_virtual_controller(void)
{
	Result state_rc = 0, detach_rc = 0, buffer_rc = 0;
	if (virtual_device_ready)
	{
		controller_state.buttons = 0;
		controller_state.analog_stick_l.x = 0;
		controller_state.analog_stick_l.y = 0;
		controller_state.analog_stick_r.x = 0;
		controller_state.analog_stick_r.y = 0;
		state_rc = hiddbgSetHdlsState(controller_handle, &controller_state);
		detach_rc = hiddbgDetachHdlsVirtualDevice(controller_handle);
		if (R_FAILED(detach_rc)) return (detach_rc);
		virtual_device_ready = false;
		memset(&controller_handle, 0, sizeof(controller_handle));
	}
	if (work_buffer_attached)
	{
		buffer_rc = hiddbgReleaseHdlsWorkBuffer(session_id);
		if (R_FAILED(buffer_rc)) return (buffer_rc);
		work_buffer_attached = false;
		memset(&session_id, 0, sizeof(session_id));
	}
	print_to_file(arq, "virtual controller released\n");
	return (R_FAILED(state_rc) ? state_rc : 0);
}

void	finalize(void)
{
	if (socket_fd >= 0)
	{
		close(socket_fd);
		socket_fd = -1;
	}
	release_virtual_controller();
}

Result	apply_device_state(int packet_size, packet new_device_state)
{
	Result	rc;

	if (new_device_state.magic_number != MAGIC_NUMBER
		|| new_device_state.packet_size != packet_size)
		return (1);
	if (!virtual_device_ready)
	{
		rc = attach_virtual_controller();
		if (R_FAILED(rc))
			return (rc);
	}

	// print_to_file(arq, "setando coisas\n");
	// print_to_file(arq, "has_buttons: %d\n", new_device_state.packet_type & HAS_BUTTONS);

	if (new_device_state.packet_type & HAS_BUTTONS)
	{
		// print_to_file(arq, "Botoes: %d\n", new_device_state.packet_type);
		controller_state.buttons = new_device_state.payload.keys;
	}

	if (new_device_state.packet_type & HAS_RIGHT_ANALOG)
	{
		controller_state.analog_stick_r.x = new_device_state.payload.analog_right_x;
		controller_state.analog_stick_r.y = new_device_state.payload.analog_right_y;
	}

	if (new_device_state.packet_type & HAS_LEFT_ANALOG)
	{
		controller_state.analog_stick_l.x = new_device_state.payload.analog_left_x;
		controller_state.analog_stick_l.y = new_device_state.payload.analog_left_y;
	}

	rc = hiddbgSetHdlsState(controller_handle, &controller_state);

	// print_to_file(arq, "new controller state: %d\n", controller_state.buttons);

	return (rc);
}


Result apply_device_state_v2(int packet_size, packet_v2 new_device_state)
{
    packet legacy_state = {0};
    if (new_device_state.magic_number != MAGIC_NUMBER
        || new_device_state.packet_size != packet_size
        || packet_size != (int)sizeof(packet_v2)
        || new_device_state.version != PADLINK_PROTOCOL_V2)
        return 1;
    legacy_state.magic_number = new_device_state.magic_number;
    legacy_state.packet_size = sizeof(packet);
    legacy_state.packet_type = new_device_state.packet_type;
    legacy_state.payload = new_device_state.payload;
    return apply_device_state(sizeof(packet), legacy_state);
}
