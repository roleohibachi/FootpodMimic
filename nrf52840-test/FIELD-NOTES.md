# Field Notes — nRF52840 BLE+ANT Footpod

Working notes from the December 2026 bench + treadmill sessions. Companion to
`README.md`; raw boot capture in `field-log/`, bench workflow scripts in
`tools/bench/`.

## 1. Cold boot restores ANT+ RF (key finding)

**Symptom.** After flashing via UF2 (bootloader jump), the dongle emitted ANT+
internally (~4 events/s in the periodic log) but an ANT+ stick received **0 pages
in 30 s**.

**Diagnosis.** The bootloader-jump boot left ANT+ RF dead. A *true power cycle*
(unplug/replug, or battery insert) restored valid RF: **86 pages from device 12345
in 30 s** (`received {80:1, 1:56, 2:28, 81:1}`).

**Remedy.** Always cold boot before trusting ANT+ RF. At the treadmill, inserting
the power/battery *is* a cold boot, so the field scenario brings ANT+ up correctly.
If the watch/phone does not see the sensor right after power-on, power cycle once.

**Evidence.** `field-log/coldboot.log` — clean boot from uptime 0: `RESETREAS=0`,
LFCLK crystal-sourced (`LFCLKSTAT 0x10001`), `BLE advertising FootpodMimic`,
ANT events 0→343 over ~90 s.

Related transient: one replug failed USB enumeration (`error -71`, "device
descriptor read failed"); resolved by retry/reseat. Hardware/USB, not firmware.

## 2. Treadmill field test (Dec 27, 2026)

- Dongle carried to the treadmill (BLE + ANT+ only, no USB at the belt).
- **BLE needed one power cycle to come up, then was stable.** Consistent with §1:
  power cycling brings the radios up cleanly.
- **Pace cross-check:** footpod **19:20 min/mi** vs treadmill display **20:00
  min/mi** → footpod read **~3.4% fast** at this walking speed (~3 mph).
- Note: the firmware *does* read the hall input (real sensor edges take priority
  over the opt-in USB bench injection), so the `README.md` "does not read the
  treadmill sensor" caveat understates what this build does on a belt.

## 3. Calibration analysis

Speed is strictly linear in `BELT_MM_PER_PULSE` (`belt.c`:
`speed256 = BELT_MM_PER_PULSE * 256000 * count / total_interval_us`), so a single
scale factor corrects the pace:

    new mm/pulse = 710 × (footpod pace ÷ treadmill pace)
                 = 710 × 19.33 ÷ 20.0 ≈ 686

**Adjustment: `BELT_MM_PER_PULSE` 710 → 686** (applied in the following commit).

Caveats: single data point at walking speed, where belt displays are least
accurate. Verify at a second speed — if the ~3.4% gap holds, 686 is solid. Gold
standard for absolute truth: measure real belt distance per pulse (mark the belt,
run N pulses, measure the distance).

## 4. Bench workflow (scripts in `tools/bench/`, assume the /tmp toolchain env)

| Script | Purpose |
|---|---|
| `fp_build.sh` | Build `bench`/`sensor` UF2 (NCS 3.2.4, Zephyr SDK 0.17.4) |
| `fp_flash.py` | Verify-then-flash to `/media/<user>/MDK-DONGLE` |
| `fp_ant.py` / `fp_usb_ant.py` | ANT+ receive diagnostics (OpenANT) |
| `fp_coldboot.sh` | Capture serial boot log across a replug |
