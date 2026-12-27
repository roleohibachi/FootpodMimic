"""Check this project's app-only image against the specific, previously inspected MDK layout."""
from pathlib import Path
import argparse
import struct

START = 0x1000
LIMIT = 0xAB000
STORAGE_END = 0xAD000


def require(ok, message):
    if not ok:
        raise ValueError(message)


def check(build):
    zephyr = build / "zephyr"
    device_tree = (zephyr / "zephyr.dts").read_text()
    require('compatible = "nrf52840_mdk_usb_dongle"' in device_tree, "wrong board")
    for prop in ("gpio-as-nreset", "nfct-pins-as-gpios"):
        require(prop not in device_tree, f"unwanted UICR property {prop}")
    ninja = (build / "build.ninja").read_text()
    for flag in ("GPIO_AS_PINRESET", "NFCT_PINS_AS_GPIOS"):
        require(flag not in ninja, f"unwanted pin flag {flag}")
    config = (zephyr / ".config").read_text()
    require("CONFIG_NRF_APPROTECT_LOCK=y" not in config, "debug locking enabled")
    require("CONFIG_FLASH_LOAD_OFFSET=0x1000\n" in config, "wrong load offset")
    require("CONFIG_FLASH_LOAD_SIZE=0xAA000\n" in config, "application region overlaps settings")
    require("reg = < 0xab000 0x2000 >;" in device_tree, "wrong settings partition")
    binary = (zephyr / "zephyr.bin").read_bytes()
    uf2 = (zephyr / "zephyr.uf2").read_bytes()
    count = (len(binary) + 255) // 256
    require(count > 0 and len(uf2) == 512 * count, "bad UF2 size")
    require(START + count * 256 <= LIMIT, "image outside application region")
    for number in range(count):
        block = uf2[512 * number:512 * (number + 1)]
        expected = (0x0A324655, 0x9E5D5157, 0x2000, START + 256 * number,
                    256, number, count, 0xADA52840)
        require(struct.unpack_from("<8I", block) == expected, f"unexpected block {number}")
        require(struct.unpack_from("<I", block, 508)[0] == 0x0AB16F30, "bad trailer")
        payload = binary[256 * number:256 * (number + 1)]
        require(block[32:288] == payload.ljust(256, b'\0'), f"binary mismatch {number}")
    sp, reset = struct.unpack_from("<II", binary)
    require(0x20000000 < sp <= 0x20040000 and sp % 8 == 0, "invalid stack pointer")
    require(START <= reset < START + len(binary) and reset & 1, "invalid reset vector")
    print(f"{count} app blocks [{START:#x}, {START + count * 256:#x}), "
          f"reset {reset:#x}, matches binary, pin programming flags absent", flush=True)
    return uf2


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build", type=Path)
    check(parser.parse_args().build)
