"""External isolated bench only. No production CAN connection."""
import argparse
import queue
import threading
import time

import can


def messages(command, source, coolant, oil):
    if command == "loss":
        return
    # These profiles hold EEC1 at 1800 RPM while other PGNs change.
    profile = command
    if profile in {"hot", "low-oil", "both", "no-oil", "no-coolant", "oil-error"}:
        command = "1800"
        if profile in {"hot", "both"}:
            coolant = 95
        if profile in {"low-oil", "both"}:
            oil = 120
    values = {"na": 0xFFFF, "error": 0xFE00, "reserved": 0xFB00}
    if command != "no-rpm":
        if command in values:
            raw = values[command]
        else:
            rpm = float(command)
            if not 0 <= rpm <= 8031.875:
                raise ValueError("Expected 0..8031.875 RPM")
            raw = round(rpm * 8)
        data = bytearray([255] * 8)
        data[3:5] = raw.to_bytes(2, "little")
        yield can.Message(arbitration_id=0x0CF00400 | source, data=data,
                          is_extended_id=True)
    for pgn, index, value in [(65262, 0, coolant + 40), (65263, 3, round(oil / 4))]:
        if (profile == "no-oil" and pgn == 65263) or (profile == "no-coolant" and pgn == 65262):
            continue
        if profile == "oil-error" and pgn == 65263:
            value = 254
        data = bytearray([255] * 8)
        data[index] = value
        yield can.Message(arbitration_id=0x18000000 | (pgn << 8) | source,
                          data=data, is_extended_id=True)


def keyboard(commands):
    try:
        while True:
            commands.put(input().strip().lower())
    except EOFError:
        return


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--interface", choices=["virtual", "pcan", "socketcan"], default="virtual")
    parser.add_argument("--channel")
    parser.add_argument("--kbps", type=int, choices=[250, 500], default=250)
    parser.add_argument("--source", type=lambda s: int(s, 0), default=0)
    parser.add_argument("--rpm", default="1800")
    parser.add_argument("--coolant", type=int, default=80, help="degrees C")
    parser.add_argument("--oil", type=int, default=360, help="kPa")
    parser.add_argument("--scenario", action="store_true")
    parser.add_argument("--bench", action="store_true", help="Confirm isolated bench bus")
    args = parser.parse_args()
    if args.interface != "virtual" and not args.bench:
        parser.error("Physical transmission requires --bench on an isolated test bus")
    if not (0 <= args.source <= 253 and -40 <= args.coolant <= 210 and 0 <= args.oil <= 1000):
        parser.error("Source or measurement outside range")
    channel = args.channel or {"pcan": "PCAN_USBBUS1", "socketcan": "can0", "virtual": "test"}[args.interface]
    commands = queue.Queue(4)
    sequence = "0 200 600 1800 1500 1300 1800 0 2300 1800 hot low-oil both no-oil no-coolant oil-error 1800 na error reserved no-rpm loss 1800".split()
    print("Isolated bench:", args.interface, channel, flush=True)
    if not args.scenario:
        print("Enter RPM, hot, low-oil, both, no-oil, no-coolant, oil-error, na, error, reserved, no-rpm, loss or quit")
        threading.Thread(target=keyboard, args=(commands,), daemon=True).start()
    current = args.rpm
    with can.Bus(interface=args.interface, channel=channel, bitrate=args.kbps * 1000) as bus:
        start = time.monotonic()
        previous = None
        while True:
            if args.scenario:
                index = int((time.monotonic() - start) / 4)
                if index >= len(sequence):
                    break
                current = sequence[index]
            elif not commands.empty():
                current = commands.get()
            if current == "quit":
                break
            try:
                frames = list(messages(current, args.source, args.coolant, args.oil))
            except ValueError as error:
                print(error)
                current = previous or "loss"
                continue
            if current != previous:
                print(current, flush=True)
                previous = current
            for frame in frames:
                bus.send(frame, timeout=0.1)
            time.sleep(0.05)


if __name__ == "__main__":
    main()
