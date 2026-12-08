"""발표 촬영용 NO_EDGE 회차를 가상 CAN으로 재생한다."""

import argparse
import asyncio
import uuid

from .can_rx.codec import State
from .can_rx.samples import NS_PER_MS
from .tcp_can_mock import TcpCanMock
from .tcp_stream import run_tcp_server

ARMED_NS = 2_000 * NS_PER_MS
FAULT_NS = 3_200 * NS_PER_MS
FEEDBACK_MISSING = 1 << 2
NO_EDGE = 2


class NoEdgeDemo(TcpCanMock):
    def __init__(self):
        super().__init__(boot_id=1)
        self.run_id = None
        self.armed_ns = None
        self.result = None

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

        if self.armed_ns is None:
            return
        if motor.state not in (State.TEST_ARMED, State.TEST_ACTIVE):
            # STOP, heartbeat 만료, 연결 종료 시 이전 회차의 예약 동작을 폐기한다.
            self.armed_ns = None
            self.run_id = None
            return

        elapsed = now_ns - self.armed_ns
        if motor.state == State.TEST_ARMED and elapsed >= ARMED_NS:
            motor.state = State.TEST_ACTIVE
            motor.next_state_ns = now_ns
            self.publish_motor(now_ns)
        elif motor.state == State.TEST_ACTIVE and elapsed >= FAULT_NS:
            motor.latch_fault(FEEDBACK_MISSING)
            motor.stop_and_renew()
            motor.next_state_ns = now_ns
            self.publish_motor(now_ns)
            self.armed_ns = None
            # 촬영용 시나리오의 결과이며 실측 GPIO 판정은 사용하지 않는다.
            self.result = "PASS"

    def publish_motor(self, now_ns):
        for frame in self.bus.motor.tick(now_ns):
            self.controller.receive(frame, now_ns)

    def snapshot(self, session, now):
        snapshot = super().snapshot(session, now)
        snapshot["services"]["fpga"] = "OK"
        if self.run_id is not None:
            snapshot["test"] = {
                "run_id": self.run_id,
                "scenario_id": NO_EDGE,
                "status": self.result or (
                    "RUNNING" if self.bus.motor.state == State.TEST_ACTIVE else "IDLE"
                ),
                "reason": "EXPECTED_FAULT_CONFIRMED" if self.result else None,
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
