# GameSir G7 Pro 8K for SteamOS

Keep **up to 8,000 Hz (8 kHz) USB polling** on the wireless receiver and bind **L4, R4, L5 and R5** independently in Steam Input. Gyro and rumble work too. No firmware flash.

**[Download for SteamOS x86-64](https://github.com/tomkimberlin/gamesir-g7-pro-8k-steamos/releases/latest/download/gamesir-bridge-linux-x86_64.tar.gz)** · [Releases and checksums](https://github.com/tomkimberlin/gamesir-g7-pro-8k-steamos/releases/latest)

| Wireless mode tested | Receiver USB polling | Four extra buttons + gyro in Steam Input |
| --- | ---: | :---: |
| Native GameSir | 1,000 Hz | Yes |
| XInput | 8,000 Hz | No |
| **XInput with this bridge** | **8,000 Hz** | **Yes** |

**What does 8 kHz mean?** The host can poll the USB receiver every 0.125 ms. In one game, stick changes on Steam Input’s virtual Xbox controller typically arrived every 2 ms (about 500 Hz). We haven’t measured a latency advantage over native GameSir mode. [See the measurements](NOTES.md#measurements).

## Install

1. Connect in **XInput** mode over 2.4 GHz. In Desktop Mode, check that `lsusb -d 3537:1035` lists your receiver.
2. Extract the download, open the folder in Konsole and run `sudo ./install.sh`.
3. Stay in XInput. Steam → Settings → Controller should show **GameSir-G7 Pro 8K**.

Run `sudo /etc/gamesir-bridge/uninstall.sh` to remove the bridge and restore the Xbox driver. Do this before installing an update.

## Steam Input polling rate (optional)

The bridge leaves Steam’s global settings alone. To request 8 kHz in Steam Input, open `steam://open/console` in Desktop Mode and enter `controller_rate 125`. Check with `controller_rate`. Restore the 500 Hz default with `controller_rate 2000`.

This changes the requested interval for all Steam Input controllers. A readback of `125` confirms the setting only. [Gaming Mode startup, other rates and rollback](https://gist.github.com/tomkimberlin/f93f56ff83ce287506a16747bc65ec6d).

## Bind buttons

Select a game → **controller icon → Edit Layout → Buttons**. Enable Steam Input and back grips if prompted. L4/R4 are the rear buttons. L5/R5 are the extra bumpers. Use **View Layout** to check defaults and **Edit Layout → Gyro** for motion.

**Launcher mouse controls** · On Steam’s default layout, briefly hold the GameSir logo and move the right stick. RB left-clicks, LB right-clicks and X opens the keyboard.

## Compatibility

Tested on SteamOS 3.10.3 with the `deck` user, one `3537:1035` receiver and revision 1.37. Other IDs, Bluetooth and wired mode are unsupported.

Motion and extra buttons updated at about 245 Hz. [Troubleshooting](NOTES.md#troubleshooting)
