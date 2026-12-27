"""Feed simulated belt edges to the USB test build, without changing persistent settings."""
import argparse
import time
import serial
from serial.tools.list_ports import comports


def send(command, serial_number):
    matches = [p for p in comports() if (p.vid, p.pid) == (0x2fe3, 4)
               and p.serial_number == serial_number]
    if len(matches) != 1:
        raise RuntimeError("Expected exactly one matching Makerdiary with the Zephyr CDC application")
    with serial.Serial(matches[0].device, 115200, timeout=0.4, write_timeout=2) as port:
        time.sleep(.15)
        port.write(f"\nbench {command}\n".encode("ascii"))
        port.flush()
        print(time.strftime("%T"), f"Sent 'bench {command}' to {port.name}", flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("command", choices=["8", "12", "stop", "plain", "cadence", "stride"])
    parser.add_argument("--serial", required=True, help="Exact USB serial for this test board")
    options = parser.parse_args()
    send(options.command, options.serial)
