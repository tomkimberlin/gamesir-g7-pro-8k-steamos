# How it works

The service claims USB interface 0 from xpad and reads Xbox 360 input directly. Interface 1 supplies the four extra buttons and motion over GameSir report 0x12. The bridge combines them into a virtual GameSir pad (`3537:10b8`) using Linux UHID. It forwards rumble to the receiver.

The launcher opens /dev/uhid and drops privileges to deck. A udev rule grants access to the matching virtual controller. The physical receiver needs normal seat access to usbfs and hidraw. No custom kernel module or changes to Steam's global settings are required.

## Steam shortcuts

`sudo ./install.sh --steam-shortcuts` enables two actions across games. Press Capture (+) for Guide + RT (Steam screenshot). Tap and release M for Guide + A (Quick Access). Both were verified in a game on SteamOS. Custom Guide bindings can change the results.

The bridge reads byte 60 of the enhanced report. Steam’s SDL mapping has a Share input (`misc1`) and four paddles, with no separate M input. The option consumes Share and sends the shortcuts on the same virtual pad. The receiver can still send Print Screen separately. No Steam layouts are edited.

Tap M alone for up to 650 ms. The bridge waits 235 ms after release to filter double taps. Holding M longer or combining it with another button suppresses Quick Access. During each shortcut the bridge briefly sets other buttons and sticks to neutral (about 180 ms) to avoid triggering other Guide commands. Motion reports continue.

The installer creates `/etc/gamesir-bridge/steam-shortcuts` only when requested. The service checks for this file when it connects to the receiver. Uninstalling removes it.

## Measurements

On one SteamOS 3.10.3 machine, Steam recognized all four paddle mappings. Steam's SDL runtime reported each press independently, both sticks, both triggers and all three gyro axes. Rumble was confirmed on the controller.

- On the same 2.4 GHz receiver (revision 1.37), native GameSir mode settled at a 1 ms USB input interval (1,000 Hz). XInput kept its 125 µs interval (8,000 Hz) with the bridge running. The bridge reads the extra controls through a second interface, so the primary interface can stay in XInput.
- In native GameSir mode, the receiver sent 11,983 reports in 12 seconds. During steady movement, the left stick position changed about 100 times per second. Many reports repeated the previous position.
- With live movement the busiest measured second had 4,631 changed stick packets and 4,687 virtual reports including telemetry. No matched before-and-after latency test was performed.
- In a separate eight-second throughput test, Steam's controller thread read about 8,000 reports per second, estimated from bytes read divided by report size. This test repeated the current position. It measures throughput, not fresh samples or in-game delivery.
- During one game, Steam read about 2,270–4,272 reports per second. Stick changes on Steam’s virtual Xbox pad were typically 2.007 ms apart (about 500 Hz). The bridge does not change Steam Input's client-wide polling interval. A game can see a lower rate than the receiver.
- SDL reports a nominal sensor rate of 1,000 Hz. Physical motion updates were about 240–250 Hz. Games that use SDL's generated timestamps may need gyro sensitivity adjustments.

## Troubleshooting

- Check `systemctl status gamesir-bridge` and `journalctl -u gamesir-bridge -n 15`.
- If the controller stays in Xbox mode, check `lsusb -t` for a 480M link, open Steam and replug the receiver. The bridge waits for a high-speed connection and a live telemetry stream. If Steam misses the startup window, run `sudo systemctl restart gamesir-bridge`.
- For normal Xbox input run `sudo systemctl disable --now gamesir-bridge`. Replug if necessary. To resume, run `sudo systemctl enable --now gamesir-bridge`.
- Stopping the service and restarting it were tested. Check it after SteamOS updates or suspend. Remove the previous release before installing an update.

## Build

On Linux with a C compiler and Linux userspace headers, run `make check`. The self-test checks report translation without USB access. Build a portable x86-64 binary with `make CC="zig cc -target x86_64-linux-musl" LDFLAGS="-static -s"` in a clean checkout. The release uses Zig 0.14.1.

The optional `--probe` mode takes over the receiver for 24 seconds. Only run it with the service stopped. For a short diagnostic while the service is active, send SIGUSR2 to the worker process to log rate counters for three minutes. SIGUSR1 requests the idle throughput test. Real main-controller input interrupts that test.

## Protocol references

[SDL GameSir HIDAPI](https://github.com/libsdl-org/SDL/blob/main/src/joystick/hidapi/SDL_hidapi_gamesir.c) for native reports and rumble, [Linux xpad](https://github.com/torvalds/linux/blob/master/drivers/input/joystick/xpad.c) for the Xbox USB layout, and [PandaPro8K](https://github.com/Ab0ut47Pandas/PandaPro8K/blob/main/src/bridge/panda_enhanced_stream.cpp) and [Deadband](https://github.com/broroeror/deadband/blob/main/vendors/gamesir/enhanced.py) for the extra input fields.
