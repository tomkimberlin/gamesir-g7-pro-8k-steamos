# How it works

The service claims USB interface 0 from xpad and reads Xbox 360 input directly. Interface 1 supplies the four extra buttons and motion over GameSir report 0x12. The bridge combines them into a virtual GameSir pad (`3537:10b8`) using Linux UHID. It forwards rumble to the receiver.

The launcher opens /dev/uhid and drops privileges to deck. A udev rule grants access to the matching virtual controller. The physical receiver needs normal seat access to usbfs and hidraw. No custom kernel module or changes to Steam's global settings are required.

## Measurements

On one SteamOS 3.10.3 machine, Steam recognized all four paddle mappings. Steam's SDL runtime reported each press independently, both sticks, both triggers and all three gyro axes. Rumble was confirmed on the controller.

- On the same 2.4 GHz receiver (revision 1.37), native GameSir mode settled at a 1 ms USB input interval (1,000 Hz). XInput kept its 125 µs interval (8,000 Hz) with the bridge running. The bridge reads the extra controls through a second interface, so the primary interface can stay in XInput.
- In native GameSir mode, the receiver sent 11,983 reports in 12 seconds. During steady movement, the left stick position changed about 100 times per second. Many reports repeated the previous position.
- With live movement the busiest measured second had 4,631 changed stick packets and 4,687 virtual reports including telemetry. No matched before-and-after latency test was performed.
- In a separate eight-second throughput test, Steam's controller thread read about 8,000 reports per second, estimated from bytes read divided by report size. This test repeated the current position. It measured how many reports Steam could read. It did not measure fresh samples or game delivery.
- During one game, Steam read about 2,270–4,272 reports per second. Stick changes on Steam’s virtual Xbox pad were typically 2.007 ms apart (about 500 Hz). This measures changes at the virtual device. The game’s own read rate and end-to-end latency remain unknown. We haven’t run the same game test with plain XInput or native GameSir mode.
- SDL reports a nominal sensor rate of 1,000 Hz. Physical motion updates were about 240–250 Hz. Games that use SDL's generated timestamps may need gyro sensitivity adjustments.

## Steam Input polling interval

The measurements above used Steam’s default 2,000 µs interval. The Steam client on our test machine reported `2000` for `controller_rate`. We requested 125 µs, restored 2,000 µs, then verified the optional Gaming Mode service set it back to 125 µs and exited.

With [Input Rate for Decky](https://github.com/tomkimberlin/decky-input-rate) set to 8,000 Hz, we compared the GameSir bridge and Steam’s virtual Xbox gamepad over the same one-second windows. The best single-stick window had 4,595 changes at the bridge and 4,428 at Steam’s output. Moving both sticks gave 4,963 and 4,810 respectively. A packet changing both sticks counted once.

These are separate runs from the 500 Hz test above. The counts measure changed positions. We haven’t measured how often the game reads them or how much latency changes.

The [Steam Input polling guide](https://gist.github.com/tomkimberlin/f93f56ff83ce287506a16747bc65ec6d) covers the console command and the optional user service. Both work independently of this bridge. Removing the bridge leaves that setting alone.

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
