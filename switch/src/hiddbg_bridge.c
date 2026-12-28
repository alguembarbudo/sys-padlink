#include <switch.h>
#include <switch/services/bsd.h>
#include <switch/runtime/devices/socket.h>
#include <switch/runtime/hosversion.h>

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <string.h>

extern int switch_bsd_last_errno(void);

static HiddbgHdlsSessionId g_session;
static HiddbgHdlsHandle g_controller;
static HiddbgHdlsState g_state;
static bool g_sm_ready;
static bool g_hiddbg_ready;
static bool g_work_buffer_ready;
static bool g_controller_ready;
static int g_hiddbg_init_stage;
static u8 g_work_buffer[0x1000] __attribute__((aligned(0x1000)));

int32_t hiddbg_bridge_init_stage(void) {
    return g_hiddbg_init_stage;
}

static int g_udp_socket = -1;
static bool g_bsd_ready;

// Default BSD transfer-memory requirements are 0x234000 bytes. Keep a
// page-aligned buffer in static storage so bsdInitialize does not allocate it
// through the newlib/devoptab allocator.
static u8 g_bsd_tmem[0x240000] __attribute__((aligned(0x1000)));

static u32 switch_bsd_version(void) {
    if (hosversionBefore(3, 0, 0)) return 1;
    if (hosversionBefore(4, 0, 0)) return 2;
    if (hosversionBefore(5, 0, 0)) return 3;
    if (hosversionBefore(6, 0, 0)) return 4;
    if (hosversionBefore(8, 0, 0)) return 5;
    if (hosversionBefore(9, 0, 0)) return 6;
    if (hosversionBefore(13, 0, 0)) return 7;
    if (hosversionBefore(16, 0, 0)) return 8;
    return 9;
}

int32_t switch_services_init(void) {
    Result rc;

    if (g_sm_ready) {
        return 0;
    }

    rc = smInitialize();
    if (R_FAILED(rc)) {
        return (int32_t)rc;
    }
    g_sm_ready = true;
    return 0;
}

int32_t hiddbg_bridge_init(void) {
    Result rc;
    SetSysFirmwareVersion firmware;

    if (g_hiddbg_ready) {
        return 0;
    }

    g_hiddbg_init_stage = 1; // SM service manager
    rc = switch_services_init();
    if (rc != 0) {
        return rc;
    }

    g_hiddbg_init_stage = 2; // system settings service
    rc = setsysInitialize();
    if (R_FAILED(rc)) {
        return (int32_t)rc;
    }

    g_hiddbg_init_stage = 3; // obtain actual Horizon version for libnx ABI selection
    rc = setsysGetFirmwareVersion(&firmware);
    setsysExit();
    if (R_FAILED(rc)) {
        return (int32_t)rc;
    }
    hosversionSet(MAKEHOSVERSION(firmware.major, firmware.minor, firmware.micro));

    g_hiddbg_init_stage = 4; // hid:dbg service
    rc = hiddbgInitialize();
    if (R_FAILED(rc)) {
        return (int32_t)rc;
    }
    g_hiddbg_ready = true;

    // Do not create a controller during boot2. The first valid input packet
    // will attach the HDLS work buffer and publish the virtual Pro Controller.
    g_hiddbg_init_stage = 5; // hiddbg ready; controller not attached
    return 0;
}

int32_t hiddbg_bridge_release(void) {
    Result rc;

    if (g_controller_ready) {
        g_state.buttons = 0;
        g_state.analog_stick_l.x = 0;
        g_state.analog_stick_l.y = 0;
        g_state.analog_stick_r.x = 0;
        g_state.analog_stick_r.y = 0;
        // Detaching is the definitive release operation. A failed neutral-state
        // update must not prevent cleanup of the device and its work buffer.
        (void)hiddbgSetHdlsState(g_controller, &g_state);

        rc = hiddbgDetachHdlsVirtualDevice(g_controller);
        if (R_FAILED(rc)) {
            return (int32_t)rc;
        }

        g_controller_ready = false;
        memset(&g_controller, 0, sizeof(g_controller));
    }

    if (g_work_buffer_ready) {
        rc = hiddbgReleaseHdlsWorkBuffer(g_session);
        if (R_FAILED(rc)) {
            return (int32_t)rc;
        }

        g_work_buffer_ready = false;
        memset(&g_session, 0, sizeof(g_session));
    }

    g_state = (HiddbgHdlsState){0};
    return 0;
}

static int32_t hiddbg_bridge_attach(void) {
    Result rc;
    bool attached = false;

    if (g_controller_ready) {
        return 0;
    }
    if (!g_hiddbg_ready) {
        return -1;
    }

    if (!g_work_buffer_ready) {
        g_hiddbg_init_stage = 6; // HDLS transfer-memory work buffer
        rc = hiddbgAttachHdlsWorkBuffer(&g_session, g_work_buffer, sizeof(g_work_buffer));
        if (R_FAILED(rc)) {
            return (int32_t)rc;
        }
        g_work_buffer_ready = true;
    }

    HiddbgHdlsDeviceInfo device = {0};
    device.deviceType = HidDeviceType_FullKey3;
    device.npadInterfaceType = HidNpadInterfaceType_Bluetooth;
    device.singleColorBody = RGBA8_MAXALPHA(35, 90, 210);
    device.singleColorButtons = RGBA8_MAXALPHA(20, 20, 20);
    device.colorLeftGrip = RGBA8_MAXALPHA(20, 65, 150);
    device.colorRightGrip = RGBA8_MAXALPHA(20, 65, 150);

    g_hiddbg_init_stage = 7; // create the virtual Pro Controller
    rc = hiddbgAttachHdlsVirtualDevice(&g_controller, &device);
    if (R_FAILED(rc)) {
        (void)hiddbg_bridge_release();
        return (int32_t)rc;
    }
    g_controller_ready = true;

    g_state = (HiddbgHdlsState){0};
    g_state.battery_level = 4;
    g_state.flags = BIT(0); // IsPowered on Horizon 9.0.0+

    g_hiddbg_init_stage = 8; // publish initial powered state
    rc = hiddbgSetHdlsState(g_controller, &g_state);
    if (R_FAILED(rc)) {
        (void)hiddbg_bridge_release();
        return (int32_t)rc;
    }

    g_hiddbg_init_stage = 9; // ask hid:dbg to confirm the device is attached
    rc = hiddbgIsHdlsVirtualDeviceAttached(g_session, g_controller, &attached);
    if (R_FAILED(rc)) {
        (void)hiddbg_bridge_release();
        return (int32_t)rc;
    }
    if (!attached) {
        (void)hiddbg_bridge_release();
        return -1;
    }

    g_hiddbg_init_stage = 10; // verified and ready for input
    return 0;
}

int32_t hiddbg_bridge_apply(uint32_t buttons, int32_t left_x, int32_t left_y) {
    int32_t rc;

    if (!g_hiddbg_ready) {
        return -1;
    }

    if (!g_controller_ready) {
        rc = hiddbg_bridge_attach();
        if (rc != 0) {
            return rc;
        }
    }

    g_state.buttons = buttons;
    g_state.analog_stick_l.x = left_x;
    g_state.analog_stick_l.y = left_y;
    return (int32_t)hiddbgSetHdlsState(g_controller, &g_state);
}

void hiddbg_bridge_shutdown(void) {
    (void)hiddbg_bridge_release();

    if (g_hiddbg_ready) {
        hiddbgExit();
        g_hiddbg_ready = false;
    }

    // Keep the global SM session alive: the independent BSD receiver
    // also resolves bsd:s/bsd:u through the service manager.
    g_hiddbg_init_stage = 0;
}

int32_t switch_net_init(void) {
    BsdInitConfig config = *bsdGetDefaultInitConfig();
    config.version = switch_bsd_version();
    config.tmem_buffer = g_bsd_tmem;
    config.tmem_buffer_size = sizeof(g_bsd_tmem);

    Result rc = bsdInitialize(&config, 3, BsdServiceType_System);
    if (R_FAILED(rc)) {
        return (int32_t)rc;
    }
    g_bsd_ready = true;

    g_udp_socket = bsdSocket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (g_udp_socket < 0) {
        int error = switch_bsd_last_errno();
        bsdExit();
        g_bsd_ready = false;
        return error > 0 ? -error : -1;
    }

    int flags = bsdFcntl(g_udp_socket, F_GETFL, 0);
    if (flags < 0 || bsdFcntl(g_udp_socket, F_SETFL, flags | O_NONBLOCK) < 0) {
        int error = switch_bsd_last_errno();
        bsdClose(g_udp_socket);
        g_udp_socket = -1;
        bsdExit();
        g_bsd_ready = false;
        return error > 0 ? -error : -1;
    }

    struct sockaddr_in local = {0};
    local.sin_family = AF_INET;
    local.sin_port = htons(6000);
    local.sin_addr.s_addr = htonl(INADDR_ANY);

    if (bsdBind(g_udp_socket, (const struct sockaddr *)&local, sizeof(local)) < 0) {
        int error = switch_bsd_last_errno();
        bsdClose(g_udp_socket);
        g_udp_socket = -1;
        bsdExit();
        g_bsd_ready = false;
        return error > 0 ? -error : -1;
    }

    return 0;
}

int32_t switch_net_recv(
    uint8_t *buffer,
    size_t capacity,
    uint32_t *source_ip,
    uint16_t *source_port
) {
    if (!g_bsd_ready || g_udp_socket < 0) {
        return -ENOTCONN;
    }

    struct sockaddr_in source = {0};
    socklen_t source_length = sizeof(source);
    ssize_t received = bsdRecvFrom(
        g_udp_socket,
        buffer,
        capacity,
        0,
        (struct sockaddr *)&source,
        &source_length
    );

    if (received < 0) {
        int error = switch_bsd_last_errno();
        if (error == EAGAIN || error == EWOULDBLOCK) {
            return 0;
        }
        return error > 0 ? -error : -1;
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
    if (!g_bsd_ready || g_udp_socket < 0) {
        return -ENOTCONN;
    }

    struct sockaddr_in destination = {0};
    destination.sin_family = AF_INET;
    destination.sin_port = htons(destination_port);
    destination.sin_addr.s_addr = htonl(destination_ip);

    ssize_t sent = bsdSendTo(
        g_udp_socket,
        data,
        length,
        0,
        (const struct sockaddr *)&destination,
        sizeof(destination)
    );

    if (sent < 0) {
        int error = switch_bsd_last_errno();
        return error > 0 ? -error : -1;
    }
    return (size_t)sent == length ? 0 : -EIO;
}

void switch_net_shutdown(void) {
    if (g_udp_socket >= 0) {
        bsdClose(g_udp_socket);
        g_udp_socket = -1;
    }
    if (g_bsd_ready) {
        bsdExit();
        g_bsd_ready = false;
    }
}
