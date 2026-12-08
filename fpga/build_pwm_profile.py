"""Build the 100 MHz A/B replay ROM from the confirmed PB3/PB4 capture."""
import argparse
import csv
from decimal import Decimal, ROUND_HALF_UP
import hashlib
import json
from pathlib import Path

CLOCK_HZ = 100_000_000
DURATION = 7 * CLOCK_HZ
DEPTH = 32768


def read_profile(source):
    events = []
    previous_time = Decimal(-1)
    previous_state = None
    with source.open(encoding="utf-8-sig", newline="") as stream:
        for row in csv.DictReader(stream):
            time = Decimal(row["Time [s]"])
            bits = row["PB3(SCLK)"], row["PB4(MISO)"]
            if not time.is_finite() or time < 0 or time <= previous_time:
                raise ValueError("capture timestamps must be finite and strictly increasing")
            if any(bit not in ("0", "1") for bit in bits):
                raise ValueError("PB3/PB4 must contain only 0 or 1")
            state = (int(bits[0]) << 1) | int(bits[1])
            if previous_state is not None and state != previous_state:
                if (state ^ previous_state) == 3:
                    raise ValueError("both A/B bits change at the same timestamp")
                events.append((time, state))
            previous_state = state
            previous_time = time
    if not events or events[0][1] != 0:
        raise ValueError("this capture must begin replay at its first transition to A/B=00")
    origin = events[0][0]
    if previous_time < origin + 7:
        raise ValueError("capture does not cover seven seconds after the first transition")
    words = []
    last_cycle = 0
    last_state = 0
    reverse_edges = 0
    forward_next = {0: 1, 1: 3, 3: 2, 2: 0}
    for time, state in events[1:]:
        cycle = int(((time - origin) * CLOCK_HZ).to_integral_value(rounding=ROUND_HALF_UP))
        if cycle >= DURATION:
            break
        if cycle <= last_cycle + 2:
            raise ValueError("edges are too close for the synchronous replay ROM")
        if state != forward_next[last_state]:
            reverse_edges += 1
        words.append((cycle << 2) | state)
        last_cycle, last_state = cycle, state
    if not words or len(words) >= DEPTH:
        raise ValueError("capture must have 1..32767 replay transitions")
    manifest = {
        "profile_id": "pwm25-2s-pwm75-5s",
        "source": source.name,
        "source_sha256": hashlib.sha256(source.read_bytes()).hexdigest(),
        "channels": {"A": "PB3(SCLK)", "B": "PB4(MISO)"},
        "clock_hz": CLOCK_HZ,
        "source_start_s": str(origin),
        "duration_s": 7,
        "reported_drive_conditions": [{"pwm": 25, "seconds": 2}, {"pwm": 75, "seconds": 5}],
        "pwm_command_boundary_measured": False,
        "transitions": len(words),
        "reverse_edges_relative_to_basic_encoder": reverse_edges,
        "initial_ab": "00",
        "filtering": "none; short pulses and reverse transitions preserved",
        "timestamp_rounding": "absolute times rounded to nearest 10 ns, ties up",
    }
    # The repeated terminal word holds the last state; it never loops the capture.
    terminal = (DURATION << 2) | last_state
    return words + [terminal] * (DEPTH - len(words)), manifest


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", nargs="?", type=Path, default=Path(__file__).with_name("pwm.csv"))
    args = parser.parse_args()
    words, manifest = read_profile(args.source)
    rtl = Path(__file__).parent / "can_do_encoder_test/can_do_encoder_test.srcs/sources_1/new"
    (rtl / "pwm_profile.mem").write_text("".join(f"{word:08x}\n" for word in words), encoding="ascii")
    output = Path(__file__).with_name("pwm_profile.json")
    output.write_text(json.dumps(manifest, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print(json.dumps(manifest, indent=2, ensure_ascii=False))


if __name__ == "__main__":
    main()
