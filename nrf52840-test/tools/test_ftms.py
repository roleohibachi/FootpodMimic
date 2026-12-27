"""Verify RSC and FTMS together and across reconnects on a specific board."""
import argparse
import asyncio
import struct
import time

from bleak import BleakClient, BleakScanner
from bleak.uuids import normalize_uuid_16

RSC = normalize_uuid_16(0x1814)
FTMS = normalize_uuid_16(0x1826)
RSC_DATA = normalize_uuid_16(0x2a53)
FTMS_DATA = normalize_uuid_16(0x2acd)
FTMS_FEATURES = normalize_uuid_16(0x2acc)


def log(*args):
    print(time.strftime('%T'), *args, flush=True)


async def run(args):
    for cycle in range(args.cycles):
        def matches(device, ad):
            return device.address.upper() == args.address.upper() and {RSC, FTMS}.issubset(ad.service_uuids)
        device = await BleakScanner.find_device_by_filter(matches, timeout=args.scan)
        if not device:
            raise RuntimeError('did not find both RSC and FTMS service UUIDs in advertisement')
        async with BleakClient(device, timeout=15) as client:
            features = bytes(await client.read_gatt_char(FTMS_FEATURES))
            if features != bytes([4, 0, 0, 0, 0, 0, 0, 0]):
                raise ValueError(f'unexpected FTMS features {features.hex()}')
            svc = client.services.get_service(FTMS)
            if svc is None or svc.get_characteristic(normalize_uuid_16(0x2ad9)):
                raise ValueError('FTMS missing or unexpectedly exposes control')
            queues = {RSC_DATA: asyncio.Queue(), FTMS_DATA: asyncio.Queue()}
            for uuid in queues:
                await client.start_notify(uuid, lambda _, data, q=queues[uuid]: q.put_nowait(bytes(data)))
            for _ in range(args.samples):
                rsc = await asyncio.wait_for(queues[RSC_DATA].get(), 5)
                ftms = await asyncio.wait_for(queues[FTMS_DATA].get(), 5)
                if len(rsc) != 8 or rsc[0] != 2 or len(ftms) != 7 or ftms[:2] != b'\x04\x00':
                    raise ValueError(f'unexpected packet RSC={rsc.hex()} FTMS={ftms.hex()}')
                rsc_speed = struct.unpack_from('<H', rsc, 1)[0] * 3.6 / 256
                ftms_speed = struct.unpack_from('<H', ftms, 2)[0] / 100
                rd = struct.unpack_from('<I', rsc, 4)[0] / 10
                fd = int.from_bytes(ftms[4:7], 'little')
                log('RSC', round(rsc_speed, 3), 'FTMS', ftms_speed, 'km/h; distance', rd, fd, 'm')
                if abs(ftms_speed - rsc_speed) > 0.02:
                    raise ValueError('RSC and FTMS speeds differ')
                if args.speed is not None and abs(ftms_speed - args.speed) > 0.1:
                    raise ValueError(f'expected {args.speed} km/h')
                if abs(rd - fd) > 2:
                    raise ValueError('RSC and FTMS distances differ')
        log('disconnect', cycle + 1, '/', args.cycles)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('address')
    parser.add_argument('--scan', type=int, default=30)
    parser.add_argument('--samples', type=int, default=4)
    parser.add_argument('--cycles', type=int, default=3)
    parser.add_argument('--speed', type=float)
    asyncio.run(run(parser.parse_args()))
