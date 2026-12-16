#include <switch.h>

static HiddbgHdlsSessionId g_session;
static HiddbgHdlsHandle g_controller;
static HiddbgHdlsState g_state;
static bool g_hiddbg_ready;
static bool g_work_buffer_ready;
static bool g_controller_ready;
static u8 g_work_buffer[0x1000] __attribute__((aligned(0x1000)));

int32_t hiddbg_bridge_init(void) {
    Result rc;
    SetSysFirmwareVersion firmware;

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

    rc = smInitialize();
    if (R_FAILED(rc)) {
        return (int32_t)rc;
    }

    rc = hiddbgInitialize();
    smExit();
    if (R_FAILED(rc)) {
        return (int32_t)rc;
    }
    g_hiddbg_ready = true;

    rc = hiddbgAttachHdlsWorkBuffer(&g_session, g_work_buffer, sizeof(g_work_buffer));
    if (R_FAILED(rc)) {
        hiddbgExit();
        g_hiddbg_ready = false;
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
        hiddbgReleaseHdlsWorkBuffer(g_session);
        g_work_buffer_ready = false;
        hiddbgExit();
        g_hiddbg_ready = false;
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
}
