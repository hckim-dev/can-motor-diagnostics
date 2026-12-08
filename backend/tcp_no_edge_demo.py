"""발표 촬영용 NO_EDGE 회차를 가상 CAN으로 재생한다."""

import argparse
import asyncio
import time
import uuid
from collections import deque

from .can_rx.codec import State
from .can_rx.samples import NS_PER_MS
from .tcp_can_mock import TcpCanMock
from .tcp_stream import run_tcp_server

ARMED_NS = 2_000 * NS_PER_MS
FAULT_NS = 8_000 * NS_PER_MS
FEEDBACK_MISSING = 1 << 2
NO_EDGE = 2
WAVEFORM_HALF = 20
QUADRATURE = ((0, 0), (0, 1), (1, 1), (1, 0))


class NoEdgeDemo(TcpCanMock):
    def __init__(self):
        super().__init__(boot_id=1)
        self.run_id = None
        self.armed_ns = None
        self.result = None
        self.injected = False
        self.events = deque()

    def add_event(self, code, elapsed_ns):
        if self.client is not None:
            self.events.append({
                "event_id": str(uuid.uuid4()),
                "category": "모의 시험",
                "code": code,
                "severity": "info",
                "context": {
                    "run_id": self.run_id,
                    "elapsed_ms": elapsed_ns // NS_PER_MS,
                },
            })

    def notifications(self):
        while self.events:
            yield "event", self.events.popleft()

    def stream_closed(self):
        self.events.clear()

    def step_bus(self, now_ns):
        super().step_bus(now_ns)
        motor = self.bus.motor
        if self.result is not None and motor.state == State.STOPPED:
            self.run_id = None
            self.result = None

        if motor.state == State.TEST_ARMED and self.armed_ns is None:
            self.run_id = str(uuid.uuid4())
            self.armed_ns = now_ns
            self.result = None
            self.injected = False
            self.add_event("시험 준비 완료", 0)

        if self.armed_ns is None:
            return
        if motor.state not in (State.TEST_ARMED, State.TEST_ACTIVE):
            # STOP, heartbeat 만료, 연결 종료 시 이전 회차의 예약 동작을 폐기한다.
            self.armed_ns = None
            self.run_id = None
            return

        elapsed = now_ns - self.armed_ns
        injection_ns = (ARMED_NS + FAULT_NS) // 2
        if motor.state == State.TEST_ARMED and elapsed >= ARMED_NS:
            motor.state = State.TEST_ACTIVE
            motor.next_state_ns = now_ns
            self.publish_motor(now_ns)
            self.add_event("정상 A/B 전이 시작", elapsed)
        if motor.state == State.TEST_ACTIVE and elapsed >= injection_ns and not self.injected:
            self.injected = True
            self.add_event("NO_EDGE 주입 · A/B 전이 중단", elapsed)
        if motor.state == State.TEST_ACTIVE and elapsed >= FAULT_NS:
            motor.latch_fault(FEEDBACK_MISSING)
            motor.stop_and_renew()
            motor.next_state_ns = now_ns
            self.publish_motor(now_ns)
            self.armed_ns = None
            # 촬영용 시나리오의 결과이며 실측 GPIO 판정은 사용하지 않는다.
            self.result = "PASS"
            self.add_event("FEEDBACK_MISSING 검출 · 시험 PASS", elapsed)

    def publish_motor(self, now_ns):
        for frame in self.bus.motor.tick(now_ns):
            self.controller.receive(frame, now_ns)

    def snapshot(self, session, now):
        snapshot = super().snapshot(session, now)
        snapshot["services"]["fpga"] = "OK"
        phase = "시험 준비 버튼으로 시작"
        points = []
        progress = 0.0
        if self.run_id is not None:
            if self.result:
                phase = "예상 고장 확인 · FEEDBACK_MISSING"
                progress = WAVEFORM_HALF * 2
            elif self.bus.motor.state == State.TEST_ACTIVE:
                phase = "NO_EDGE 주입 · A/B 전이 중단" if self.injected else "정상 A/B 신호 재생 중"
                elapsed = max(0, time.monotonic_ns() - self.armed_ns - ARMED_NS)
                maximum = WAVEFORM_HALF * 2 if self.injected else WAVEFORM_HALF
                progress = min(maximum, elapsed * 2 * WAVEFORM_HALF / (FAULT_NS - ARMED_NS))
            else:
                phase = "시험 준비 완료 · A/B 재생 대기"
            if self.result or self.bus.motor.state == State.TEST_ACTIVE:
                points = [
                    QUADRATURE[min(index, WAVEFORM_HALF - 1) % len(QUADRATURE)]
                    for index in range(int(progress) + 1)
                ]
            snapshot["test"] = {
                "run_id": self.run_id,
                "scenario_id": NO_EDGE,
                "status": self.result or (
                    "RUNNING" if self.bus.motor.state == State.TEST_ACTIVE else "IDLE"
                ),
                "reason": phase,
            }
        snapshot["demo_waveform"] = {
            "phase": phase, "points": points, "injection_index": WAVEFORM_HALF,
            "progress": progress, "injected": self.injected and bool(points),
        }
        return snapshot


async def serve(port):
    demo = NoEdgeDemo()
    await run_tcp_server(demo, "127.0.0.1", port, demo.run_bus)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", type=int, default=15001)
    args = parser.parse_args()
    asyncio.run(serve(args.port))


if __name__ == "__main__":
    main()
