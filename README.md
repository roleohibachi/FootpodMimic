# FootpodMimic

A treadmill sensor project derived from [imwitti/FootpodMimic](https://github.com/imwitti/FootpodMimic). The upstream ESP32 sketches remain in the repository root. This fork adds firmware for the Makerdiary nRF52840 MDK USB Dongle, developed with an AssaultRunner Pro and its existing Hall sensor.

The nRF52840 firmware sends belt speed and distance over BLE Running Speed and Cadence (RSC), BLE Fitness Machine Service (FTMS), and ANT+ Stride Speed and Distance. The Garmin Forerunner 920XT has been tested over ANT+. The [firmware README](nrf52840-test/README.md) describes wiring, builds, and test limitations.

## Calibration

The [calibration page](https://roleohibachi.github.io/FootpodMimic/) connects to the sensor with Web Bluetooth and saves millimeters per pulse. The sensor does not need Wi-Fi. Chrome on Android supports the page. iOS Safari does not currently support Web Bluetooth. The page's source is in [`docs/`](docs/). Visit the page once while online and leave it open briefly to let it save its files; it can then be reopened offline in the same browser. Browser storage must remain available and the browser may remove cached files if storage is cleared or needed elsewhere.

The default is 686 mm per pulse, derived from one comparison against the treadmill display. Verify it against a measured belt distance when practical. The value affects BLE and ANT+ speed and distance and persists across power cycles. Calibration can be changed by a nearby BLE client while the sensor is advertising, so use it in a trusted setting.

## Project history

Original project and sketches by [imwitti](https://github.com/imwitti/FootpodMimic). The upstream repository does not currently declare a license. No license is asserted here for upstream material. The nRF52840 build uses Garmin's ANT SDK evaluation configuration for noncommercial evaluation. It is a home project and has not been certified as an ANT+ or Bluetooth product.
