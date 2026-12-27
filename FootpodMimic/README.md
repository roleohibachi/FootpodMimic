# FootpodMimic test sketch

This Arduino sketch targets Espressif's Arduino ESP32 core 4.0 BLE API (`BLE.h`). Install the ESP32 board package through Arduino IDE Boards Manager and select the actual board and port. Use a core version containing the rewritten 4.0 API; record the exact version used. This sketch has not yet been compiled or tested on hardware.

The BLE server exposes the same Running Speed and Cadence measurement and sensor position UUIDs as `main.cpp`. Core 4.0 automatically re-advertises on disconnect; the sketch explicitly enables that behavior and checks advertising every two seconds to let a second client connect. It permits up to two clients at a time in its advertising policy; the board package's Bluetooth configuration must also support two connections. Notifications go to subscribed clients through the 4.0 `notify()` broadcast API.

## Before uploading

- The original firmware backup configures GPIO 26 with an internal pull-up and a falling-edge interrupt. This sketch matches that configuration; confirm the existing wiring before connecting it.
- The recovered treadmill sketch uses 710 mm per accepted sensor pulse. This sketch uses that value and follows its interval-based pulse filter and speed calculation. Verify the result against the treadmill: the recovered source may not be the exact version that was installed.
- Uploading replaces the firmware on the board. Preserve a backup of the existing firmware if possible before uploading; this sketch cannot recover its calibration. The cadence, stride length, and distance fields remain the original fixed placeholders, not actual measurements.

## Test

Open Serial Monitor at 115200 baud. With the treadmill safely stopped, find `FootpodMimic` in a BLE scanner and subscribe to Running Speed and Cadence Measurement (0x2A53). Connect and subscribe from a second device while the first remains connected; both should receive updates once per second. Disconnect or unsubscribe either device and confirm the other continues receiving, then reconnect without rebooting. A third client is not supported by this sketch's advertising policy. Finally, verify sensor pulse counts and calibrate speed against a trusted reference before relying on readings. Log any advertising restart errors and connection counts from Serial Monitor.

References: [BLE 4.0 guide](https://docs.espressif.com/projects/arduino-esp32/en/latest/libraries/ble.html), [BLE API](https://docs.espressif.com/projects/arduino-esp32/en/latest/api_reference/ble.html), [Espressif multi-client advertising guidance](https://docs.espressif.com/projects/esp-faq/en/latest/esp-faq-en-master.pdf).
