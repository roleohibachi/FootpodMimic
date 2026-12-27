"""Receive a specific ANT+ SDM on the PC's ANT USB stick using OpenANT."""
import argparse
import collections
import threading
import time

from openant.devices import ANTPLUS_NETWORK_KEY
from openant.easy.channel import Channel
from openant.easy.node import Node


def check(args):
    counts = collections.Counter()
    speeds = []
    previous = None
    distance16 = 0
    errors = []
    requested_at = 0.0

    def receive(packet):
        nonlocal previous, distance16, requested_at
        if len(packet) < 8:
            errors.append("short SDM packet")
            return
        page = packet[0]
        counts[page] += 1
        if page == 1:
            value = (packet[3] << 4) | (packet[4] >> 4)
            if previous is not None:
                distance16 += (value - previous) & 0xfff
            previous = value
            if packet[1] >= 200:
                errors.append("invalid fractional seconds")
        if page in (1, 2):
            speed = ((packet[4] & 15) * 256 + packet[5]) * 3.6 / 256
            speeds.append(speed)
            if len(speeds) <= 3 or speed != speeds[-2] or len(speeds) % 30 == 0:
                print(time.strftime("%T"), f"page {page}, {speed:.3f} km/h, "
                      f"received distance change {distance16/16:.3f} m", flush=True)
        elif counts[page] == 1:
            print(f"Page {page}: {bytes(packet[:8]).hex(' ')}", flush=True)
        if args.requests and time.monotonic() - requested_at > 3:
            wanted = next((p for p in (22, 16) if not counts[p]), None)
            if wanted:
                # Request two broadcasts. Queue the reverse-channel message
                # without blocking the OpenANT receive callback.
                node.ant.send_acknowledged_data(channel.id, [70, 255, 255, 255, 255, 2, wanted, 1])
                requested_at = time.monotonic()
        if page == 22 and (packet[1] & 7) != 7:
            errors.append("time/distance/speed not marked valid")

    node = Node()
    timer = None
    try:
        node.set_network_key(0, ANTPLUS_NETWORK_KEY)
        channel = node.new_channel(Channel.Type.BIDIRECTIONAL_RECEIVE)
        channel.set_id(args.device, 124, 0)
        channel.set_period(8134)
        channel.set_rf_freq(57)
        channel.set_search_timeout(255)
        channel.on_broadcast_data = receive
        channel.on_acknowledge_data = receive
        channel.open()
        print(time.strftime("%T"), "Listening for ANT+ foot pod", args.device, flush=True)
        timer = threading.Timer(args.seconds, node.stop)
        timer.daemon = True
        timer.start()
        node.start()
    finally:
        if timer:
            timer.cancel()
        node.stop()

    print("Received pages", dict(counts), flush=True)
    if not counts[1] or not counts[2]:
        errors.append("missing ANT+ speed page 1 or 2")
    if args.requests and not (counts[22] and counts[16]):
        errors.append("missing requested capabilities or totals")
    if args.speed is not None and any(abs(speed - args.speed) > .1 for speed in speeds):
        errors.append(f"unexpected speed, expected {args.speed} km/h")
    if errors:
        raise SystemExit(", ".join(set(errors)))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--device", type=int, default=12345)
    parser.add_argument("--seconds", type=int, default=40)
    parser.add_argument("--speed", type=float, help="Expected speed in km/h")
    parser.add_argument("--requests", action="store_true", help="Request SDM pages 22 and 16")
    opts = parser.parse_args()
    if not 1 <= opts.device <= 65535 or opts.seconds < 1:
        parser.error("Use a specific nonzero sensor ID and a positive duration")
    check(opts)
