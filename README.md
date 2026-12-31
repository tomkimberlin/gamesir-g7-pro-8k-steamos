# GameSir G7 Pro 8K for SteamOS

Keep **up to 8,000 Hz (8 kHz) USB polling** on the wireless receiver and bind **L4, R4, L5 and R5** independently in Steam Input. Gyro and rumble work too. No firmware flash.

**[Download for SteamOS x86-64](https://github.com/tomkimberlin/gamesir-g7-pro-8k-steamos/releases/latest/download/gamesir-bridge-linux-x86_64.tar.gz)** · [Releases and checksums](https://github.com/tomkimberlin/gamesir-g7-pro-8k-steamos/releases/latest)

| Wireless mode tested | Receiver USB polling | Four extra buttons + gyro in Steam Input |
| --- | ---: | :---: |
| Native GameSir | 1,000 Hz | Yes |
| XInput | 8,000 Hz | No |
| **XInput with this bridge** | **8,000 Hz** | **Yes** |

**What does 8 kHz mean?** SteamOS can poll the USB receiver every 0.125 ms. Steam Input has a separate setting. At 8 kHz, we measured up to **4,810 stick changes per second** on Steam’s virtual gamepad. [See the measurements](NOTES.md#steam-input-polling-interval).

## Install

1. Connect in **XInput** mode over 2.4 GHz. In Desktop Mode, check that `lsusb -d 3537:1035` lists your receiver.
2. Extract the download, open the folder in Konsole and run `sudo ./install.sh`.
3. Stay in XInput. Steam → Settings → Controller should show **GameSir-G7 Pro 8K**.

Run `sudo /etc/gamesir-bridge/uninstall.sh` to remove the bridge and restore the Xbox driver. Do this before installing an update.

## Steam Input polling rate (optional)

[Input Rate for Decky](https://github.com/tomkimberlin/decky-input-rate) lets you choose **500 Hz to 8 kHz** in Quick Access. In a game, select **Test gamepad output** and circle a stick for three seconds. The bridge itself leaves this setting alone.

Without Decky, open `steam://open/console` in Desktop Mode. Enter `controller_rate 125` to request 8 kHz, `controller_rate` to check it, or `controller_rate 2000` to restore 500 Hz. [Other rates and startup instructions](https://gist.github.com/tomkimberlin/f93f56ff83ce287506a16747bc65ec6d).

This setting applies to all Steam Input controllers. A readback of `125` confirms the requested interval. Games may read input less often.

<details>
<summary>See the Decky panel</summary>

<img src="https://raw.githubusercontent.com/tomkimberlin/decky-input-rate/main/assets/input-rate.png" width="348" alt="Input Rate in Decky with 8,000 Hz selected">

</details>

## Bind buttons

Select a game → **controller icon → Edit Layout → Buttons**. Enable Steam Input and back grips if prompted. L4/R4 are the rear buttons. L5/R5 are the extra bumpers. Use **View Layout** to check defaults and **Edit Layout → Gyro** for motion.

**Launcher mouse controls** · On Steam’s default layout, briefly hold the GameSir logo and move the right stick. RB left-clicks, LB right-clicks and X opens the keyboard.

## Compatibility

Tested on SteamOS 3.10.3 with the `deck` user, one `3537:1035` receiver and revision 1.37. Other IDs, Bluetooth and wired mode are unsupported.

Motion and extra buttons updated at about 245 Hz. [Troubleshooting](NOTES.md#troubleshooting)
