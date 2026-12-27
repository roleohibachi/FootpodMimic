"""Connect by BLE address, check RSC service, subscribe and repeat without pairing."""
import argparse
import asyncio
import struct
import time

from bleak import BleakClient, BleakScanner
from bleak.uuids import normalize_uuid_16

SERVICE = normalize_uuid_16(0x1814)
MEAS = normalize_uuid_16(0x2A53)
FEATURES = normalize_uuid_16(0x2A54)


def log(*args):
    print(time.strftime("%T"), *args, flush=True)


def decode(payload):
    flags, speed, steps = struct.unpack_from("<BHB", payload)
    size = 4 + (2 if flags & 1 else 0) + (4 if flags & 2 else 0)
    if flags & 0xf8 or len(payload) != size:
        raise ValueError(f"Malformed RSC measurement: {payload.hex()}")
    distance = struct.unpack_from("<I", payload, size - 4)[0] / 10 if flags & 2 else None
    return speed * 3.6 / 256, steps, distance


async def check(args):
    for i in range(args.cycles):
        log(f"Scan {i+1}/{args.cycles}", args.address)
        seen = {}
        def match(device, ad):
            if device.address.upper() != args.address.upper():
                return False
            seen["ad"] = ad
            return SERVICE in ad.service_uuids

        device = await BleakScanner.find_device_by_filter(match, timeout=args.scan)
        if not device:
            raise TimeoutError(f"RSC not advertised by {args.address}, {seen=}")
        ad = seen["ad"]
        log("RSC", ad.local_name, ad.rssi, "dBm")
        queue = asyncio.Queue()
        async with BleakClient(device, timeout=15) as client:
            service = client.services.get_service(SERVICE)
            if service is None:
                raise ValueError("Advertised RSC service missing in GATT")
            meas = service.get_characteristic(MEAS)
            if meas is None or "notify" not in meas.properties:
                raise ValueError("RSC measurement notifications missing")
            features = await client.read_gatt_char(FEATURES)
            if len(features) != 2:
                raise ValueError("Bad RSC feature length")
            log("Connected. RSC features", features.hex(" "),
                "characteristics", [c.uuid[4:8] for c in service.characteristics])
            await client.start_notify(meas, lambda _sender, data: queue.put_nowait(bytes(data)))
            for _ in range(args.samples):
                data = await asyncio.wait_for(queue.get(), timeout=5)
                speed, cadence, distance = decode(data)
                log(f"{speed:.3f} km/h, {cadence} steps/min, distance {distance} m", data.hex(" "))
                if args.speed is not None and abs(args.speed - speed) > 0.1:
                    raise ValueError(f"Expected {args.speed} km/h")
            # Disconnect while subscribed, the normal case for a stopped app.
        log(f"Disconnected, cycle {i+1} passed")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("address")
    parser.add_argument("--scan", type=float, default=15)
    parser.add_argument("--cycles", type=int, default=3)
    parser.add_argument("--samples", type=int, default=4)
    parser.add_argument("--speed", type=float, help="Expected speed in km/h")
    opts = parser.parse_args()
    if min(opts.cycles, opts.samples, opts.scan) <= 0:
        parser.error("Use a positive number of cycles, samples and seconds")
    asyncio.run(check(opts))
