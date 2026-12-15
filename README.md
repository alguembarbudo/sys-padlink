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

1. Connect the Switch and 3DS to the same local network. They do not need to use the same Wi-Fi band: the 3DS uses 2.4 GHz, while the Switch can use either 2.4 or 5 GHz.
2. Boot the Switch with the sysmodule installed and enabled.
3. Launch `padlink.3dsx` on the Nintendo 3DS.
4. The 3DS client broadcasts a discovery request and uses the Switch's response to determine its IPv4 address.
5. If automatic discovery does not find the Switch, create `sdmc:/3ds/padlink.ini` on the 3DS SD card. Put the Switch IPv4 address on the first line of this file. The client uses this address as a fallback.

### Wi-Fi bands and network separation

- A 2.4 GHz connection on the 3DS and a 5 GHz connection on the Switch work together when the router bridges both bands to the same local network and allows devices to communicate.
- Automatic discovery uses UDP broadcast. It normally works only inside the same local broadcast network (typically the same subnet/VLAN).
- If the router places the two bands in different routed subnets or VLANs, enter the Switch's IPv4 address in `sdmc:/3ds/padlink.ini`. The router must allow routed UDP traffic on port `6000` between the two devices and permit the reply traffic back to the 3DS.
- Guest Wi-Fi, AP/client isolation, or firewall rules that block communication between wireless clients can prevent PadLink from working, even when both devices have internet access.
- No internet access or port forwarding is required; this is communication within your local network.

The client opens a native setup menu on the 3DS before initialising the network service. Use the D-Pad to move, A to confirm, and B to return from the button editor.

### Controller menu and settings

- **Start PadLink** saves the current settings and starts the network client.
- **Profile** switches between Standard Pro, A/B Swap, and X/Y Swap presets. Highlight Profile and press left/right or A to cycle presets.
- **Button Mapping** opens a 14-entry editor. Use D-Pad up/down to select a Switch control and left/right to assign a 3DS input; A advances to the next input and B returns. Choose NONE to disable a target. The same 3DS button may drive more than one Switch button.
- **Touch Right Stick** enables or disables the bottom touchscreen as the Pro Controller's right analog stick.
- **Menu Screen** displays the interface on both screens, the top screen, or the bottom screen. The choice also controls which display shows connection status.
- **Blackout Unused** blanks the screen that is not selected for the menu. This is a visual blackout (black framebuffer), not a hardware backlight shutdown. When disabled, the unused screen shows a small status panel.
- **Input Test** displays live button, D-Pad, Circle Pad, and touchscreen readings before connecting to the Switch.
- Settings are saved in `sdmc:/3ds/padlink.cfg` and restored the next time the app starts. The Switch address remains separately stored in `sdmc:/3ds/padlink.ini`.

### Controls

- The 3DS Circle Pad controls the Pro Controller's left analog stick.
- When enabled, the bottom touchscreen controls the Pro Controller's right analog stick. Touch near the center of the 320x240 screen (160, 120), then drag the stylus away from the center to steer. The right stick returns to neutral when the screen is released.
- The touchscreen stick reaches full deflection at approximately 90 pixels from the center on either axis.
- The default Standard Pro mapping sends A/B/X/Y to the corresponding face buttons, D-Pad to D-Pad, L/R to ZL/ZR, and START/SELECT to +/−. All mappings can be changed in the setup menu.

## Status

- Experimental project; functionality has not been fully validated on physical Switch and 3DS hardware.
- The virtual Pro Controller is created when the Switch sysmodule boots.
- The Old 3DS has no built-in C-Stick; the touchscreen provides the right-stick input instead.
- Gyroscope input is not supported.

## Contributing

We welcome contributions to Sys-PadLink. For ideas, suggestions, or bug reports, please open an issue or submit a pull request on the [upstream GitHub repository](https://github.com/DanielSurf10/sys-padlink).

## License

This project is licensed under the GNU General Public License v3.0 (GPL-3.0). See the [LICENSE](https://github.com/DanielSurf10/sys-padlink/blob/main/LICENSE) file for more details.

## Acknowledgements

- Thanks to the homebrew community for their continuous support and contributions.
- Special thanks to the developers of the tools and libraries that made this project possible.
