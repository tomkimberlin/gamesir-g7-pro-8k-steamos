# GameSir G7 Pro 8K for SteamOS

Keep **up to 8,000 Hz (8 kHz) USB polling** on the wireless receiver and bind **L4, R4, L5 and R5** independently in Steam Input. Gyro and rumble work too. No firmware flash.

**[Download for SteamOS x86-64](https://github.com/tomkimberlin/gamesir-g7-pro-8k-steamos/releases/latest/download/gamesir-bridge-linux-x86_64.tar.gz)** · [Releases and checksums](https://github.com/tomkimberlin/gamesir-g7-pro-8k-steamos/releases/latest)

| Wireless mode tested | Receiver USB polling | Four extra buttons + gyro in Steam Input |
| --- | ---: | :---: |
| Native GameSir | 1,000 Hz | Yes |
| XInput | 8,000 Hz | No |
| **XInput with this bridge** | **8,000 Hz** | **Yes** |

The bridge preserves the receiver’s polling setting. Games can receive input at a lower rate.

## Install

1. Connect in **XInput** mode over 2.4 GHz. In Desktop Mode, check that `lsusb -d 3537:1035` lists your receiver.
2. Extract the download, open the folder in Konsole and choose one command below.
3. Stay in XInput. Steam → Settings → Controller should show **GameSir-G7 Pro 8K**.

| Install command | Capture (+) and M |
| --- | --- |
| `sudo ./install.sh` | Standard Share input. M keeps its hardware functions. |
| `sudo ./install.sh --steam-shortcuts` | **Capture** saves a Steam screenshot. **Tap M** for Quick Access. |

The [optional shortcuts](NOTES.md#steam-shortcuts) use Steam’s default Guide bindings. To uninstall, upgrade or switch modes, run `sudo /etc/gamesir-bridge/uninstall.sh` first. This restores the standard Xbox driver.

## Bind buttons

Select a game → **controller icon → Edit Layout → Buttons**. Enable Steam Input and back grips if prompted. L4/R4 are the rear buttons. L5/R5 are the extra bumpers. Use **View Layout** to check defaults and **Edit Layout → Gyro** for motion.

**Need a mouse in a launcher?** Hold the GameSir logo and move the right stick. RB left-clicks, LB right-clicks and X opens the keyboard. Release the logo to resume play. Works with either install option on Steam’s default layout.

## Compatibility

Tested on SteamOS 3.10.3 with the `deck` user, one `3537:1035` receiver and revision 1.37. Other IDs, Bluetooth and wired mode are unsupported.

Motion and extra buttons arrived at about 245 Hz. Steam’s virtual Xbox output ran at about 500 Hz in one game. [Measurements and troubleshooting](NOTES.md#measurements)
