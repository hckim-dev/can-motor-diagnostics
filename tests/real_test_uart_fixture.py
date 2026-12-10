"""Feed representative Basys3 UART bytes to the bridge for the Qt interop test."""

import argparse
import asyncio
import signal
from functools import reduce
from operator import xor
from unittest.mock import patch

from backend.tcp_real_test_demo import BoardDemo, STALE_SECONDS, SYNC
from backend.tcp_stream import run_tcp_server


def packet(flags, samples, count=64):
    frame = SYNC + bytes([1, flags, count]) + samples
    return frame + bytes([reduce(xor, frame, 0)])


def check_stale_fragment():
    board = BoardDemo()
    frame = packet(5, bytes([0xaa]) * 16)
    with patch("backend.tcp_real_test_demo.time") as clock:
        clock.monotonic.return_value = 10
        board.receive(frame[:10])
        clock.monotonic.return_value += STALE_SECONDS + 0.01
        board.receive(frame[10:])
        assert board.frame is None
        board.receive(packet(7, bytes([0xaa]) * 16))
        assert board.frame is None
        board.receive(frame)
        assert board.frame == frame


def check_real_capture():
    board = BoardDemo()
    first = packet(2, bytes([0x1e]) * 16)
    latest = packet(2, bytes([0xe1]) * 16)
    stopped = packet(0, bytes(16))
    test = packet(1, bytes(16))
    with patch("backend.tcp_real_test_demo.time") as clock:
        clock.monotonic.return_value = 10
        board.receive(first)
        clock.monotonic.return_value += 0.1
        board.receive(latest)
        assert board.snapshot(None, 0)["demo_waveform"]["points"] == board.decode_samples(first)
        board.receive(stopped)
        view = board.snapshot(None, 0)
        assert view["motor"]["state"] == "STOPPED"
        assert view["demo_waveform"]["points"] == board.decode_samples(latest)
        assert "마지막 구동 캡처" in view["demo_waveform"]["phase"]

        board.receive(packet(2, bytes(16)))
        assert board.snapshot(None, 0)["demo_waveform"]["points"] == []
        board.receive(latest)
        assert board.snapshot(None, 0)["demo_waveform"]["points"] == board.decode_samples(latest)
        board.receive(test)
        board.receive(stopped)
        assert board.snapshot(None, 0)["demo_waveform"]["points"] == []
        board.receive(latest)
        clock.monotonic.return_value += STALE_SECONDS + 0.01
        assert board.snapshot(None, 0)["demo_waveform"]["points"] == []
        board.receive(stopped)
        assert board.snapshot(None, 0)["demo_waveform"]["points"] == []


async def feed(board):
    while board.client is None:
        await asyncio.sleep(0.01)

    toggling = bytes([0x1e])
    test_pattern = bytes([0x00, 0x55, 0xff, 0xaa]) * 2 + bytes([0xaa]) * 8
    for flags, samples in (
        (2, toggling * 16),
        (0, bytes(16)),
        (1, bytes(16)),
        (3, test_pattern),
        (5, test_pattern),
        (3, test_pattern),
        (5, test_pattern),
    ):
        frame = packet(flags, samples, count=0 if flags == 1 else 64)
        previous = board.frame
        corrupt = frame[:-1] + bytes([frame[-1] ^ 1])
        board.receive(b"noise" + corrupt)
        assert previous == board.frame

        for step in range(12):
            if flags == 3:
                prefix = samples[:step + 1]
                frame = packet(flags, prefix.rjust(16, b"\0"), count=4 * len(prefix))
            board.receive(frame[:1])
            board.receive(frame[1:11])
            assert previous == board.frame
            board.receive(frame[11:])
            assert board.frame == frame
            points = board.snapshot(None, 0)["demo_waveform"]["points"]
            if flags in (0, 2):
                assert points[:4] == [[0, 0], [0, 1], [1, 1], [1, 0]]
            elif flags == 1:
                assert points == []
            else:
                assert points[:4] == [[0, 0]] * 4
            if flags == 5:
                assert points[32:] == [[1, 0]] * 32
            previous = frame
            await asyncio.sleep(0.1)

    # Keep TCP connected while Qt detects the UART gap, then resume frames.
    await asyncio.sleep(1.1)
    idle = packet(1, bytes(16), count=0)
    for _ in range(12):
        board.receive(idle)
        assert board.snapshot(None, 0)["demo_waveform"]["points"] == []
        await asyncio.sleep(0.1)


async def run(port):
    board = BoardDemo()

    async def feed_and_stop():
        await asyncio.wait_for(feed(board), timeout=25)
        signal.raise_signal(signal.SIGINT)

    await run_tcp_server(board, "127.0.0.1", port, feed_and_stop)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", type=int, default=15108)
    check_stale_fragment()
    check_real_capture()
    asyncio.run(run(parser.parse_args().port))
