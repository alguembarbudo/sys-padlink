# Sys-PadLink

Sys-PadLink is an experimental project that allows a Nintendo 3DS to provide controller input to a Nintendo Switch through a Switch sysmodule.

![Sys-PadLink architecture](docs/architecture.svg)

## Build from source

Build the Switch sysmodule from the repository root:

```sh
make
```

The root Makefile detects `sys-padlink.json` and builds the ExeFS package `sys-padlink.nsp`.

Build the Nintendo 3DS client from the `3DS/` directory:

```sh
cd 3DS
make
```

The 3DS Makefile builds `padlink.3dsx` (and `padlink.smdh` metadata).

## Install the Switch sysmodule

1. Create the directory `atmosphere/contents/430000000000ACDB/` on the Switch SD card.
2. Copy the built `sys-padlink.nsp` to that directory as `exefs.nsp`.
3. Create the directory `atmosphere/contents/430000000000ACDB/flags/`.
4. Create an empty file named `boot2.flag` inside the `flags/` directory:
   `atmosphere/contents/430000000000ACDB/flags/boot2.flag`.
5. Reboot the Switch into Atmosphère. The sysmodule is started by Atmosphère; it is not launched from the Homebrew Menu.

## Usage

1. Connect the Switch and 3DS to the same local network. They do not need to use the same Wi-Fi band: the 3DS uses 2.4 GHz, while the Switch may use 2.4 or 5 GHz.
2. Boot the Switch with the sysmodule installed and enabled.
3. Launch `padlink.3dsx` on the Nintendo 3DS.
4. The client first checks `sdmc:/3ds/padlink.ini` and probes a valid configured Switch IP directly over unicast.
5. If no static address is configured, the client uses UDP broadcast discovery. Put the Switch IPv4 address on the first line of `sdmc:/3ds/padlink.ini` to avoid relying on broadcast discovery.

### Wi-Fi bands and routed networks

- 2.4 GHz on the 3DS and 5 GHz on the Switch are compatible when the router bridges both bands to the same local network and permits client-to-client traffic.
- Sys-PadLink first checks `sdmc:/3ds/padlink.ini` and contacts a configured Switch address directly using unicast. This can work across routed subnets/VLANs when the router allows UDP port `6000` in both directions.
- Automatic discovery uses UDP broadcast and normally stays within one broadcast domain/subnet. For separated bands or VLANs, configure the Switch IPv4 address in `sdmc:/3ds/padlink.ini` instead of relying on broadcast discovery.
- Guest Wi-Fi, AP/client isolation, or firewall rules that block communication between wireless clients can prevent the connection. Internet access and WAN port forwarding are not required.
During transmission, tap **STOP TX** at the upper-right of the lower screen to send a release command and return to the setup menu without closing the app. `START + SELECT` remains an emergency app-exit shortcut.

The client opens a native setup menu on the 3DS before initialising the network service. Use the D-Pad to move, A to confirm, and B to return from the button editor.

### Controller menu and settings

- **Start PadLink** saves the current settings and starts the network client.
- **Profile** switches between Standard Pro, A/B Swap, and X/Y Swap presets. Highlight Profile and press left/right or A to cycle presets.
- **Button Mapping** opens a 14-entry editor. Use D-Pad up/down to select a Switch control and left/right to assign a 3DS input; A advances to the next input and B returns. Choose NONE to disable a target. The same 3DS button may drive more than one Switch button.
- **Right Input** cycles through Off, Touch Stick, Virtual Pad, and C-Stick (New 3DS). The Virtual Pad uses the lower touchscreen; the 3DS supports one active touch point at a time.
- **Stick Deadzone** adjusts the analog deadzone from 0% to 40%.
- **Stick Sensitivity** adjusts the analog response from 50% to 150%.
- **Menu Screen** displays the interface on both screens, the top screen, or the bottom screen. The choice also controls which display shows connection status.
- **Blackout Unused** blanks the screen that is not selected for the menu. This is a visual blackout (black framebuffer), not a hardware backlight shutdown. When disabled, the unused screen shows a small status panel.
- **Input Test** displays live button, D-Pad, Circle Pad, and touchscreen readings before connecting to the Switch.
- Settings are saved in `sdmc:/3ds/padlink.cfg` and restored the next time the app starts. The Switch address remains separately stored in `sdmc:/3ds/padlink.ini`.

### Controls

- The 3DS Circle Pad controls the Pro Controller's left analog stick.
- In Touch Stick mode, the bottom touchscreen controls the Pro Controller's right analog stick. Touch near the center of the 320x240 screen (160, 120), then drag away from the center to steer. The right stick returns to neutral when the screen is released. Full deflection is reached at approximately 90 pixels from center on either axis.
- In Virtual Pad mode, the lower screen displays touch controls for L/ZL/R/ZR, Minus/Plus, D-Pad, and A/B/X/Y. Only one virtual button can be held by touch at a time; physical buttons can still be used simultaneously.
- On New 3DS models where IRRST initializes successfully, C-Stick mode supplies the right analog stick. On systems without C-Stick support, select Touch Stick or Virtual Pad instead.
- Deadzone and sensitivity apply to analog stick input.
- The default Standard Pro mapping sends A/B/X/Y to the corresponding face buttons, D-Pad to D-Pad, L/R to ZL/ZR, and START/SELECT to +/−. All mappings can be changed in the setup menu.

## Status

- Experimental project; the protocol v2 path and new 3DS input/telemetry features still require build and hardware/emulator validation.
- The Switch sysmodule starts without a virtual controller. The virtual Pro Controller attaches on the first valid input and is released by STOP TX or after 3 seconds without valid input.
- After sleep/wake, PSC recovery reopens the UDP socket; the controller is recreated only when the 3DS sends input again.
- The PSC + on-demand-controller QOL path passed Switch validation: attach on first valid input, immediate release on STOP TX, 3-second idle release, and reconnect after sleep/wake. A follow-up now checks lease expiry on every event-loop iteration, including during unrelated UDP traffic; that final robustness change still awaits rebuild and hardware confirmation.
- The Old 3DS has no built-in C-Stick; use Touch Stick or Virtual Pad for right-stick input.
- The connection screen reports 3DS battery percentage, Wi-Fi signal strength, and top-screen LCD brightness when the relevant system services support those readings.
- UDP protocol v2 uses sequenced input packets and binary acknowledgements while retaining the legacy v1 receiver for compatibility. See docs/PROTOCOL_V2.md.
- Gyroscope input is not supported in this implementation.

## Contributing

We welcome contributions to Sys-PadLink. For ideas, suggestions, or bug reports, please open an issue or submit a pull request on the [upstream GitHub repository](https://github.com/DanielSurf10/sys-padlink).

## License

This project is licensed under the GNU General Public License v3.0 (GPL-3.0). See the [LICENSE](https://github.com/DanielSurf10/sys-padlink/blob/main/LICENSE) file for more details.

## Acknowledgements

- Thanks to the homebrew community for their continuous support and contributions.
- Special thanks to the developers of the tools and libraries that made this project possible.
