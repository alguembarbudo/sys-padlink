#include <switch.h>

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

static HiddbgHdlsSessionId g_session;
static HiddbgHdlsHandle g_controller;
static HiddbgHdlsState g_state;
static bool g_sm_ready;
static bool g_hiddbg_ready;
static bool g_work_buffer_ready;
static bool g_controller_ready;
static u8 g_work_buffer[0x1000] __attribute__((aligned(0x1000)));

static int g_udp_socket = -1;
static bool g_socket_ready;

int32_t hiddbg_bridge_init(void) {
    Result rc;
    SetSysFirmwareVersion firmware;

    // libnx service clients (setsys, hiddbg and BSD sockets) require SM
    // to remain initialized for their entire lifetime.
    rc = smInitialize();
    if (R_FAILED(rc)) {
        return (int32_t)rc;
    }
    g_sm_ready = true;

    rc = setsysInitialize();
    if (R_FAILED(rc)) {
        return (int32_t)rc;
    }

    rc = setsysGetFirmwareVersion(&firmware);
    setsysExit();
    if (R_FAILED(rc)) {
        return (int32_t)rc;
    }

    hosversionSet(MAKEHOSVERSION(firmware.major, firmware.minor, firmware.micro));

    rc = hiddbgInitialize();
    if (R_FAILED(rc)) {
        return (int32_t)rc;
    }
    g_hiddbg_ready = true;

    rc = hiddbgAttachHdlsWorkBuffer(&g_session, g_work_buffer, sizeof(g_work_buffer));
    if (R_FAILED(rc)) {
        return (int32_t)rc;
    }
    g_work_buffer_ready = true;

    HiddbgHdlsDeviceInfo device = {0};
    device.deviceType = HidDeviceType_FullKey3;
    device.npadInterfaceType = HidNpadInterfaceType_Bluetooth;
    device.singleColorBody = RGBA8_MAXALPHA(35, 90, 210);
    device.singleColorButtons = RGBA8_MAXALPHA(20, 20, 20);
    device.colorLeftGrip = RGBA8_MAXALPHA(20, 65, 150);
    device.colorRightGrip = RGBA8_MAXALPHA(20, 65, 150);

    rc = hiddbgAttachHdlsVirtualDevice(&g_controller, &device);
    if (R_FAILED(rc)) {
        return (int32_t)rc;
    }
    g_controller_ready = true;

    g_state = (HiddbgHdlsState){0};
    g_state.battery_level = 4;
    g_state.flags = BIT(0);
    return (int32_t)hiddbgSetHdlsState(g_controller, &g_state);
}

int32_t hiddbg_bridge_apply(uint32_t buttons, int32_t left_x, int32_t left_y) {
    if (!g_controller_ready) {
        return -1;
    }

    g_state.buttons = buttons;
    g_state.analog_stick_l.x = left_x;
    g_state.analog_stick_l.y = left_y;
    return (int32_t)hiddbgSetHdlsState(g_controller, &g_state);
}

void hiddbg_bridge_shutdown(void) {
    if (g_controller_ready) {
        g_state.buttons = 0;
        g_state.analog_stick_l.x = 0;
        g_state.analog_stick_l.y = 0;
        hiddbgSetHdlsState(g_controller, &g_state);
        hiddbgDetachHdlsVirtualDevice(g_controller);
        g_controller_ready = false;
    }

    if (g_work_buffer_ready) {
        hiddbgReleaseHdlsWorkBuffer(g_session);
        g_work_buffer_ready = false;
    }

    if (g_hiddbg_ready) {
        hiddbgExit();
        g_hiddbg_ready = false;
    }

    if (g_sm_ready) {
        smExit();
        g_sm_ready = false;
    }
}

int32_t switch_net_init(void) {
    SocketInitConfig config = *socketGetDefaultInitConfig();
    config.bsd_service_type = BsdServiceType_System;
    config.num_bsd_sessions = 3;

    Result rc = socketInitialize(&config);
    if (R_FAILED(rc)) {
        return (int32_t)rc;
    }
    g_socket_ready = true;

    g_udp_socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (g_udp_socket < 0) {
        int error = errno;
        socketExit();
        g_socket_ready = false;
        return -error;
    }

    int flags = fcntl(g_udp_socket, F_GETFL, 0);
    if (flags < 0 || fcntl(g_udp_socket, F_SETFL, flags | O_NONBLOCK) < 0) {
        int error = errno;
        close(g_udp_socket);
        g_udp_socket = -1;
        socketExit();
        g_socket_ready = false;
        return -error;
    }

    struct sockaddr_in local = {0};
    local.sin_family = AF_INET;
    local.sin_port = htons(6000);
    local.sin_addr.s_addr = htonl(INADDR_ANY);

    if (bind(g_udp_socket, (const struct sockaddr *)&local, sizeof(local)) < 0) {
        int error = errno;
        close(g_udp_socket);
        g_udp_socket = -1;
        socketExit();
        g_socket_ready = false;
        return -error;
    }

    return 0;
}

int32_t switch_net_recv(
    uint8_t *buffer,
    size_t capacity,
    uint32_t *source_ip,
    uint16_t *source_port
) {
    if (!g_socket_ready || g_udp_socket < 0) {
        return -ENOTCONN;
    }

    struct sockaddr_in source = {0};
    socklen_t source_length = sizeof(source);
    ssize_t received = recvfrom(
        g_udp_socket,
        buffer,
        capacity,
        0,
        (struct sockaddr *)&source,
        &source_length
    );

    if (received < 0) {
        if (errno == EAGAIN || errno == EWOULDBLOCK) {
            return 0;
        }
        return -errno;
    }

    *source_ip = ntohl(source.sin_addr.s_addr);
    *source_port = ntohs(source.sin_port);
    return (int32_t)received;
}

int32_t switch_net_send(
    const uint8_t *data,
    size_t length,
    uint32_t destination_ip,
    uint16_t destination_port
) {
    if (!g_socket_ready || g_udp_socket < 0) {
        return -ENOTCONN;
    }

    struct sockaddr_in destination = {0};
    destination.sin_family = AF_INET;
    destination.sin_port = htons(destination_port);
    destination.sin_addr.s_addr = htonl(destination_ip);

    ssize_t sent = sendto(
        g_udp_socket,
        data,
        length,
        0,
        (const struct sockaddr *)&destination,
        sizeof(destination)
    );

    if (sent < 0) {
        return -errno;
    }
    return (size_t)sent == length ? 0 : -EIO;
}

void switch_net_shutdown(void) {
    if (g_udp_socket >= 0) {
        close(g_udp_socket);
        g_udp_socket = -1;
    }
    if (g_socket_ready) {
        socketExit();
        g_socket_ready = false;
    }
}
