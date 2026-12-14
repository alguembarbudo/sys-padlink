#include "protocol.h"
#include "utils.h"

Result	init_all(void)
{
	Result	rc_buffer = 0;
	Result	rc_device = 0;
	Result	rc_bind = 0;
	int socket_errno = 0;

	print_to_file(arq, "init_all: begin, workmem=%p size=%lu\\n",
		workmem, (unsigned long)workmem_size);

	controller_state.battery_level = 4;
	rc_buffer = hiddbgAttachHdlsWorkBuffer(&session_id, workmem, workmem_size);
	print_to_file(arq, "hiddbgAttachHdlsWorkBuffer: 0x%08X\\n",
		(unsigned int)rc_buffer);
	if (R_FAILED(rc_buffer))
		return (1);

	rc_device = hiddbgAttachHdlsVirtualDevice(&controller_handle, &controller_device);
	print_to_file(arq, "hiddbgAttachHdlsVirtualDevice: 0x%08X\\n",
		(unsigned int)rc_device);
	if (R_FAILED(rc_device))
	{
		hiddbgReleaseHdlsWorkBuffer(session_id);
		return (1);
	}

	servaddr.sin_family = AF_INET;
	servaddr.sin_addr.s_addr = INADDR_ANY;
	servaddr.sin_port = htons(PORT);

	socket_fd = socket(AF_INET, SOCK_DGRAM, 0);
	if (socket_fd == -1)
	{
		socket_errno = errno;
		print_to_file(arq, "socket(AF_INET, SOCK_DGRAM): failed errno=%d\\n",
			socket_errno);
	}
	else
	{
		print_to_file(arq, "socket: fd=%d\\n", socket_fd);
		rc_bind = bind(socket_fd, (struct sockaddr *)&servaddr, sizeof(servaddr));
		if (rc_bind != 0)
			socket_errno = errno;
		print_to_file(arq, "bind UDP %u: rc=%d errno=%d\\n",
			(unsigned int)PORT, rc_bind, socket_errno);
	}

	if (socket_fd == -1 || rc_bind != 0)
	{
		if (socket_fd != -1)
		{
			close(socket_fd);
			socket_fd = -1;
		}
		hiddbgDetachHdlsVirtualDevice(controller_handle);
		hiddbgReleaseHdlsWorkBuffer(session_id);
		return (1);
	}

	print_to_file(arq, "init_all: SUCCESS, UDP port %u bound\\n",
		(unsigned int)PORT);
	return (0);
}

void	finalize(void)
{
	close(socket_fd);
	hiddbgDetachHdlsVirtualDevice(controller_handle);
	hiddbgReleaseHdlsWorkBuffer(session_id);
}

Result	apply_device_state(int packet_size, packet new_device_state)
{
	Result	rc;

	if (new_device_state.magic_number != MAGIC_NUMBER
		|| new_device_state.packet_size != packet_size)
		return (1);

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
