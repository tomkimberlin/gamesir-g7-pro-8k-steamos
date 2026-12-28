# GameSir G7 Pro 8K for SteamOS

Keep wireless XInput polling and use **L4, R4, L5, R5, gyro and rumble** in Steam Input. Steam sees one GameSir G7 Pro 8K. No firmware flash.

**[Download for SteamOS x86-64](https://github.com/tomkimberlin/gamesir-g7-pro-8k-steamos/releases/latest/download/gamesir-bridge-linux-x86_64.tar.gz)** · [Releases and checksums](https://github.com/tomkimberlin/gamesir-g7-pro-8k-steamos/releases/latest)

## Install

1. Connect in **XInput** mode over 2.4 GHz. In Desktop Mode, check that `lsusb -d 3537:1035` lists your receiver.
2. Extract the download, open the folder in Konsole and run `sudo ./install.sh`.
3. Stay in XInput. Steam → Settings → Controller should show **GameSir-G7 Pro 8K**.

To uninstall, run `sudo /etc/gamesir-bridge/uninstall.sh`. This restores the standard Xbox driver.

## Bind buttons

Select a game → **controller icon → Edit Layout → Buttons**. Enable Steam Input and back grips if prompted. L4/R4 are the rear buttons. L5/R5 are the extra bumpers. Use **View Layout** to check defaults and **Edit Layout → Gyro** for motion.

## Compatibility

Tested on SteamOS 3.10.3 with the `deck` user, one `3537:1035` receiver and revision 1.37. Other IDs, Bluetooth and wired mode are unsupported.

The receiver keeps its 125 µs USB interval at the 8 kHz setting. **8 kHz is the polling rate.** Live stick changes vary with movement. Motion and extra buttons arrive separately at about 245 Hz. [Measurements, troubleshooting and source build](NOTES.md)
