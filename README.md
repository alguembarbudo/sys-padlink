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

1. Make sure the Switch and 3DS are connected to the same local Wi-Fi network.
2. Boot the Switch with the sysmodule installed and enabled.
3. Launch `padlink.3dsx` on the Nintendo 3DS.
4. The 3DS client broadcasts a discovery request and uses the Switch's response to determine its IPv4 address.
5. If automatic discovery does not find the Switch, create `sdmc:/3ds/padlink.ini` on the 3DS SD card. Put the Switch IPv4 address on the first line of this file. The client uses this address as a fallback.

There is no on-screen pairing process or pairing screen.

### Controls

- The 3DS Circle Pad controls the Pro Controller's left analog stick.
- The bottom touchscreen controls the Pro Controller's right analog stick. Touch near the center of the 320x240 screen (160, 120), then drag the stylus away from the center to steer. The right stick returns to neutral when the screen is released.
- The touchscreen stick reaches full deflection at approximately 90 pixels from the center on either axis.
- The 3DS A/B/X/Y buttons map to the corresponding Pro Controller face buttons; D-Pad maps to D-Pad; L/R map to ZL/ZR; START/SELECT map to +/−.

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
