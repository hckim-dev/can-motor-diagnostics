"""Send bench direction frames or monitor electrical samples and MCU TEST results."""
import argparse
import socket
import struct
import time

FRAME = struct.Struct("=IB3x8s")
ELECTRIC = struct.Struct("<HhHBB")
TEST_CASE = struct.Struct("<IBBH")
CASE_NAMES = {1: "CASE1_NORMAL", 2: "CASE2_NO_EDGE", 3: "CASE3_GAP_500", 4: "INCONCLUSIVE"}


def format_test_result(payload):
    epoch, sequence, case, gap_ms = TEST_CASE.unpack(payload)
    return (f"arm_epoch=0x{epoch:08X} arm_seq={sequence} "
            f"case={CASE_NAMES.get(case, f'UNKNOWN({case})')} gap_ms={gap_ms}")


def send(bus, direction, sequence):
    payload = struct.pack("<BBH", 0xA5, direction, sequence)
    bus.send(FRAME.pack(0x600, len(payload), payload))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("interface", help="SocketCAN interface, e.g. can0")
    parser.add_argument("action", choices=("monitor", "forward", "reverse", "stop"))
    args = parser.parse_args()
    with socket.socket(socket.AF_CAN, socket.SOCK_RAW, socket.CAN_RAW) as bus:
        bus.bind((args.interface,))
        if args.action == "monitor":
            while True:
                identifier, length, payload = FRAME.unpack(bus.recv(FRAME.size))
                if identifier == 0x211 and length == 8:
                    sequence, current, voltage, flags, age = ELECTRIC.unpack(payload)
                    current = f"{current} mA" if flags & 1 else "invalid"
                    voltage = f"{voltage} mV" if flags & 2 else "invalid"
                    print(f"{sequence}: current={current} voltage={voltage} age_10ms={age}", flush=True)
                elif identifier == 0x213 and length == TEST_CASE.size:
                    print(format_test_result(payload), flush=True)
        elif args.action == "stop":
            send(bus, 0, 0)
        else:
            direction = 1 if args.action == "forward" else 2
            sequence = 0
            try:
                while True:
                    send(bus, direction, sequence)
                    sequence = (sequence + 1) & 0xFFFF
                    time.sleep(0.05)
            finally:
                send(bus, 0, sequence)


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        pass

