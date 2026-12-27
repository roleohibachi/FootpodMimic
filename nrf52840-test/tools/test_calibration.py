"""Read or update the calibration value on a specified BLE sensor."""
import argparse
import asyncio
import struct
from bleak import BleakClient, BleakScanner

SERVICE = '6b9f9100-6b75-4b5b-9b4e-5fd7e4360c99'
VALUE = '6b9f9101-6b75-4b5b-9b4e-5fd7e4360c99'

async def main(args):
    device = await BleakScanner.find_device_by_address(args.address, timeout=40)
    if not device:
        raise RuntimeError('Sensor not found')
    async with BleakClient(device, timeout=15) as client:
        characteristic = client.services.get_service(SERVICE).get_characteristic(VALUE)
        async def read():
            return struct.unpack('<H', await client.read_gatt_char(characteristic))[0]
        before = await read()
        print('Current calibration:', before, 'mm/pulse', flush=True)
        if args.expect is not None and before != args.expect:
            raise RuntimeError('Unexpected calibration')
        if args.write is not None:
            if not 100 <= args.write <= 2000:
                raise ValueError('Out of range')
            await client.write_gatt_char(characteristic, struct.pack('<H', args.write), response=True)
            result = await read()
            print('Saved and read back:', result, 'mm/pulse', flush=True)
            if result != args.write:
                raise RuntimeError('Readback mismatch')
        if args.invalid:
            for bad in (0, 99, 2001, 65535):
                try:
                    await client.write_gatt_char(characteristic, struct.pack('<H', bad), response=True)
                except Exception:
                    pass
                else:
                    raise RuntimeError(f'Invalid value {bad} was accepted')
            if await read() != (args.write if args.write is not None else before):
                raise RuntimeError('Invalid write changed calibration')
            print('Out-of-range writes rejected', flush=True)

if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('address')
    p.add_argument('--write', type=int)
    p.add_argument('--expect', type=int)
    p.add_argument('--invalid', action='store_true')
    asyncio.run(main(p.parse_args()))
