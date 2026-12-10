"""Basys3 시연 상태를 PC의 읽기 전용 Qt TCP 스트림으로 전달한다."""

import argparse
import asyncio
import time
from functools import reduce
from operator import xor

from .tcp_stream import TcpStream, run_tcp_server

SYNC = b"\xa5\x5a"
FRAME_BYTES = 22
STALE_SECONDS = 0.45
REAL_PLOT_REFRESH_SECONDS = 0.6


class BoardDemo(TcpStream):
    source = "fpga_demo"
    capabilities = ("diagnostics_read_only",)

    def __init__(self):
        super().__init__()
        self.buffer = bytearray()
        self.frame = None
        self.received = 0.0
        self.last_read = 0.0
        self.real_latest = []
        self.real_display = []
        self.real_displayed_at = 0.0

    @staticmethod
    def decode_samples(frame):
        count = frame[4]
        samples = [
            (byte >> shift) & 3
            for byte in frame[5:21]
            for shift in (6, 4, 2, 0)
        ]
        return [[value >> 1, value & 1] for value in samples[64 - count:]]

    def update_real_capture(self, frame, now):
        flags = frame[3]
        was_running = self.frame is not None and self.frame[3] == 2
        if flags & 1 or (flags == 2 and not was_running):
            self.real_latest = []
            self.real_display = []
        if flags == 2:
            points = self.decode_samples(frame)
            if points and any(point != points[0] for point in points):
                self.real_latest = points
                if not self.real_display or now - self.real_displayed_at >= REAL_PLOT_REFRESH_SECONDS:
                    self.real_display = points
                    self.real_displayed_at = now
        elif flags == 0 and was_running:
            self.real_display = self.real_latest

    def receive(self, data):
        now = time.monotonic()
        if now - self.last_read >= STALE_SECONDS:
            self.buffer.clear()
        if now - self.received >= STALE_SECONDS:
            self.frame = None
            self.real_latest = []
            self.real_display = []
        self.last_read = now
        self.buffer.extend(data)
        while True:
            start = self.buffer.find(SYNC)
            if start == -1:
                self.buffer[:] = b"\xa5" if self.buffer.endswith(b"\xa5") else b""
                return
            del self.buffer[:start]
            if len(self.buffer) < FRAME_BYTES:
                return
            frame = self.buffer[:FRAME_BYTES]
            flags, count = frame[3:5]
            finished = bool(flags & 4)
            if (
                frame[2] != 1 or flags > 7 or count > 64
                or (finished and (flags != 5 or count != 64))
                or reduce(xor, frame, 0) != 0
            ):
                del self.buffer[0]
                continue
            del self.buffer[:FRAME_BYTES]
            self.update_real_capture(frame, now)
            self.frame = frame
            self.received = now

    def snapshot(self, session, now):
        frame = self.frame if time.monotonic() - self.received < STALE_SECONDS else None
        mode, state, link = "UNKNOWN", "UNKNOWN", "offline"
        status, phase, points = "UNKNOWN", "FPGA UART 수신 대기", []
        test_mode = False
        if frame is not None:
            flags = frame[3]
            test_mode, running, finished = (bool(flags & bit) for bit in (1, 2, 4))
            mode, link = ("TEST" if test_mode else "REAL"), "fresh"
            state = ("TEST_ACTIVE" if test_mode else "RUNNING") if running else "STOPPED"
            status = "RUNNING" if running and test_mode else "IDLE"
            if test_mode:
                points = self.decode_samples(frame)
                if finished:
                    status, phase = "DEMO_DONE", "NO_EDGE 주입 후 A/B 레벨 유지 확인"
                elif running:
                    phase = "A/B 전이 중단" if len(points) > 32 else "시험 A/B 전이 중"
                else:
                    phase = "BTNL을 눌러 NO_EDGE 시작"
            else:
                points = self.real_display
                if points:
                    phase = "실제 A/B · 3.2 ms 캡처" if running else "실제 A/B · 마지막 구동 캡처"
                else:
                    phase = "엔코더 A/B 전이 대기" if running else "BTNL을 눌러 실제 A/B 캡처"

        return {
            "motor": {"mode": mode, "state": state, "link": link, "sample": {}},
            "operator": {"link": "offline"},
            "services": {"fpga": "OK" if frame is not None else "OFFLINE", "log": "DISABLED"},
            "test": {"status": status, "scenario_id": 2 if test_mode else None, "reason": phase},
            "demo_waveform": {
                "phase": phase,
                "points": points,
                "progress": max(0, len(points) - 1),
                "injection_index": 32,
                "injected": test_mode and len(points) > 32,
                "instant": True,
                "board": True,
            },
        }


async def read_board(stream, serial, port):
    retry_logged = False
    while not stream.stopping:
        try:
            with serial.Serial(port, 115200, timeout=0.1) as connection:
                print(f"Basys3 UART connected on {port}", flush=True)
                retry_logged = False
                while not stream.stopping:
                    data = await asyncio.to_thread(connection.read, 256)
                    if data:
                        stream.receive(data)
        except (OSError, serial.SerialException) as error:
            stream.buffer.clear()
            stream.frame = None
            stream.real_latest = []
            stream.real_display = []
            if not retry_logged:
                print(f"{port}: {error}; waiting for Basys3", flush=True)
                retry_logged = True
            await asyncio.sleep(1)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--serial", required=True, help="Windows 장치 관리자의 Basys3 COM 포트")
    parser.add_argument("--port", type=int, default=15008)
    args = parser.parse_args()
    try:
        import serial
    except ImportError:
        parser.error("Windows Python에 pyserial을 설치하세요.")
    stream = BoardDemo()
    asyncio.run(run_tcp_server(
        stream, "127.0.0.1", args.port,
        lambda: read_board(stream, serial, args.serial),
    ))


if __name__ == "__main__":
    main()
