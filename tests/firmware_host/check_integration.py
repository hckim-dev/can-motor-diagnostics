"""Run from the repository root with Python 3.10+, native GCC and an XSim encoder trace."""

import argparse
import asyncio
from collections import deque
from contextlib import contextmanager
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time
from xml.etree import ElementTree

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))

from backend.can_control.tcp import TcpCanControl
from backend.can_control.wire import Opcode, encode_command, encode_operator_hello, encode_permit
from backend.can_rx.codec import CanId, Frame, State, SUPPLY_VALID, decode_frame
from backend.can_rx.samples import NS_PER_MS


def build(cc, directory, calibrated):
    fw = ROOT / "firmware/motor-stm32"
    options = ElementTree.parse(fw / ".cproject").find('.//option[@valueType="includePath"]')
    includes = ["-I" + str(fw / v.attrib["value"][3:]) for v in options]
    binary = directory / ("configured.exe" if calibrated else "default.exe")
    # Synthetic measurement limits apply only to this test binary.
    defines = ["-DTEST_SUPPLY_OFF_MV=100", "-DTEST_SUPPLY_ON_MV=1000",
               "-DTEST_SUPPLY_STABLE_MS=50", "-DTEST_FORWARD_SIGN=1"] if calibrated else []
    subprocess.run([cc, "-std=gnu11", "-O2", "-pthread", "-DUSE_HAL_DRIVER", "-DSTM32F103xB",
                    *includes, *defines, str(Path(__file__).with_name("monitor.c")),
                    "-o", str(binary)], check=True)
    return binary


class Bus:
    def __init__(self, proc):
        self.proc = proc
        self.outgoing = deque()
        self.stream = TcpCanControl(1, self.send, power_off_test=True)
        self.controller = self.stream.controller
        self.ready = self.diag = False
        self.pwm = (0, 0)

    def send(self, frame):
        self.outgoing.append(frame)
        return True

    def step(self, ms, count=0, voltage=0, sensor=True, mode=True, now_ns=None,
             bus_off=False, drop_state=False, pressed=False, rx_error=False, overrun=False):
        now_ns = ms * NS_PER_MS if now_ns is None else now_ns
        if not getattr(self, "manual_operator", False):
            self.controller.poll(now_ns)
        frames = []
        while self.outgoing and len(frames) < 3:
            frame = self.outgoing.popleft()
            if frame.can_id in (CanId.OP_HELLO, CanId.OP_PERMIT):
                self.controller.receive(frame, now_ns)
            frames.append(f"{frame.can_id:x} {frame.dlc} {frame.data.hex(' ')}")
        cmd = [ms, int(mode), count & 0xffff, voltage, int(sensor), int(bus_off),
               int(drop_state), int(pressed), int(rx_error), int(overrun), len(frames), *frames]
        print(*cmd, file=self.proc.stdin, flush=True)
        output = {}
        for line in self.proc.stdout:
            fields = line.split()
            if fields[0] == "pins":
                self.ready, self.diag = map(bool, map(int, fields[1:3]))
                self.pwm = tuple(map(int, fields[3:5]))
                return output
            kind, first, last = fields
            assert kind == "can", line
            frame = Frame(int(first, 16), bytes.fromhex(last))
            output[frame.can_id] = decode_frame(frame)
            self.controller.receive(frame, now_ns)
        raise RuntimeError(f"firmware host exited with {self.proc.poll()}")


@contextmanager
def running(binary):
    with subprocess.Popen([binary], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                          text=True, bufsize=1) as proc:
        try:
            yield Bus(proc)
        finally:
            proc.stdin.close()
            proc.wait(timeout=5)
            assert proc.returncode == 0, proc.returncode


def check_default(binary):
    with running(binary) as bus:
        for ms in range(0, 205, 5):
            bus.step(ms)
        state = bus.stream.can_receiver.state.message
        assert not state.flags & SUPPLY_VALID
        for frame in (encode_operator_hello(1), encode_permit(state.epoch, 10, ready=True),
                      encode_command(state.epoch, 1, Opcode.ARM_TEST, 0)):
            bus.send(frame)
        reply = bus.step(205)[CanId.COMMAND_RESULT]
        assert reply.result == 2 and not bus.ready and reply.resulting_state == State.STOPPED


def check_scenario(binary, counts, case):
    with running(binary) as bus:
        ctrl = bus.controller
        armed_epoch = None
        active_ms = None
        fault_ms = None
        for ms in range(0, 5355 if case == "timeout" else 1405, 5):
            if ms % 100 == 0:
                ctrl.heartbeat(ms * NS_PER_MS)
            if ms == 250:
                armed_epoch = ctrl.epoch
                assert ctrl.request("arm", Opcode.ARM_TEST, 0, ms * NS_PER_MS) is None
            if ms == 900 and case == "stop":
                assert ctrl.request("stop", Opcode.STOP, 0, ms * NS_PER_MS) is None
            index = min(max((ms - 250) // 5, 0), len(counts))
            count = counts[index - 1] if index and case != "timeout" else 0
            if case == "reverse":
                count = -count
            bus.step(ms, count, voltage=2000 if case == "supply" and ms >= 900 else 0,
                     sensor=case != "sensor" or ms < 900)
            state = bus.stream.can_receiver.state.message
            if ms == 255:
                assert state.state == State.TEST_ARMED and bus.ready
            if state.state == State.TEST_ACTIVE and active_ms is None:
                active_ms = ms
            if bus.diag and fault_ms is None:
                fault_ms = ms
        if case == "timeout":
            assert not bus.ready and state.state == State.STOPPED and state.epoch != armed_epoch
        elif case == "reverse":
            assert active_ms is None and state.state == State.TEST_ARMED
        else:
            assert active_ms == 750, (case, active_ms)
            if case == "stop":
                assert [(v.request_id, v.reason) for v in ctrl.outcomes][-1] == ("stop", "BAD_EPOCH")
                assert list(ctrl.stop_confirmations) == [
                    dict(request_id="stop", motor_epoch=armed_epoch + 1, stop_state="STOPPED")]
                assert not bus.ready and not bus.diag
            else:
                bit, expected = {"gap": (2, 1350), "supply": (6, 900), "sensor": (5, 900)}[case]
                assert fault_ms == expected, (case, fault_ms)
                assert bus.stream.can_receiver.fault.message.mask & (1 << bit)
                assert state.state == State.FAULT and not bus.ready and bus.diag
        print(f"PASS {case} (active={active_ms}, fault={fault_ms})")


def check_recovery(binary, case):
    with running(binary) as bus:
        ctrl = bus.controller
        starting_epoch = 0
        for ms in range(0, 2155, 5):
            if ms % 100 == 0:
                ctrl.heartbeat(ms * NS_PER_MS)
            if ms == 250:
                starting_epoch = ctrl.epoch
                assert ctrl.request("arm", Opcode.ARM_TEST, 0, ms * NS_PER_MS) is None
            if case == "sensor_reset" and ms == 1900:
                assert ctrl.request("reset", Opcode.RESET, 0, ms * NS_PER_MS) is None
            bus.step(ms, count=max(0, ms - 250) * 2 // 25 if case == "tx" else 0,
                     drop_state=case == "tx" and 250 <= ms < 350,
                     bus_off=case == "bus_off" and ms == 800,
                     sensor=case != "sensor_reset" or not 800 <= ms < 900,
                     mode=case != "chatter" or ms < 800 or ms >= 1400 or ms % 10 == 0)
            if case == "tx" and 250 <= ms < 350:
                assert not bus.ready
            if case == "sensor_reset" and ms == 1800:
                assert bus.diag and not bus.ready
        state = bus.stream.can_receiver.state.message
        mask = bus.stream.can_receiver.fault.message.mask
        if case == "tx":
            assert state.state == State.TEST_ACTIVE and bus.ready
        elif case == "sensor_reset":
            assert state.state == State.STOPPED and mask == 0 and not bus.diag
        else:
            assert state.state == State.FAULT and state.epoch > starting_epoch
            assert bus.diag and not bus.ready
            assert mask & (2 if case == "bus_off" else 128)
        print(f"PASS {case}")


def check_last_sequence(binary, loss=None):
    with running(binary) as bus:
        bus.manual_operator = True
        for ms in range(0, 205, 5):
            bus.step(ms)
        epoch = bus.stream.can_receiver.state.message.epoch
        bus.send(encode_operator_hello(1))
        bus.send(encode_permit(epoch, 1, ready=True))
        bus.send(encode_command(epoch, 255, Opcode.ARM_TEST, 0))
        result = bus.step(205)[CanId.COMMAND_RESULT]
        assert result.result == 1 and result.resulting_state == State.TEST_ARMED
        assert bus.ready and bus.stream.can_receiver.state.message.epoch == epoch
        bus.send(encode_permit(epoch, 2, inhibit=True))
        bus.step(210, overrun=loss == "overrun", rx_error=loss == "read")
        state = bus.stream.can_receiver.state.message
        assert not bus.ready and state.epoch == epoch + 1
        assert state.state == (State.FAULT if loss else State.STOPPED)
        assert bus.diag == bool(loss)
        print(f"PASS seq=255 ARM followed by {loss or 'STOP'}")


def check_command_history(binary):
    with running(binary) as bus:
        bus.manual_operator = True
        for ms in range(0, 205, 5):
            bus.step(ms)
        epoch = bus.stream.can_receiver.state.message.epoch
        bus.send(encode_operator_hello(1))
        bus.send(encode_permit(epoch, 1, ready=True))
        first = encode_command(epoch, 1, Opcode.ARM_TEST, 0)
        bus.send(first)
        original = bus.step(205)[CanId.COMMAND_RESULT]
        bus.send(encode_command(epoch, 2, Opcode.RESET, 0))
        second = bus.step(210)[CanId.COMMAND_RESULT]
        assert original.result == 1 and second.result == 2
        bus.send(first)
        assert bus.step(215)[CanId.COMMAND_RESULT] == original
        bus.send(encode_command(epoch, 1, Opcode.RESET, 0))
        assert bus.step(220)[CanId.COMMAND_RESULT].detail == 2  # BAD_SEQUENCE
        assert bus.ready
        print("PASS earlier command replay and conflicting payload")


def check_bench_stop(binary, cause):
    # REAL service bench uses B1 and the 4-byte direction frame.
    exhausted = cause != "STOP"
    with running(binary) as bus:
        bus.manual_operator = True
        for ms in range(0, 2710, 5):
            if ms == 100:
                bus.send(encode_operator_hello(2))
            if ms >= 100 and ms % 50 == 0:
                epoch = bus.stream.can_receiver.state.message.epoch
                stop = ms == 2450 and cause == "STOP"
                bus.send(encode_permit(epoch, ms // 50, ready=not stop, inhibit=stop))
                if ms >= 2200 and (cause != "direction timeout" or ms <= 2300):
                    seq = (ms // 50).to_bytes(2, "little")
                    bus.send(Frame(0x600, bytes([0xa5, 1]) + seq, dlc=4))
            if exhausted and ms == 2305:
                last_epoch = epoch
                bus.send(encode_command(epoch, 255, Opcode.RESET, 0))
            pressed = ms >= 2150 and (cause != "B1 release" or ms < 2450)
            if exhausted and ms == 2505:
                bus.send(encode_command(last_epoch + 1, 1, Opcode.START_REAL, 100))
            frames = bus.step(ms, mode=False, pressed=pressed, voltage=6000)
            if exhausted and ms == 2505:
                assert frames[CanId.COMMAND_RESULT].detail == 7  # NOT_CONFIGURED in this epoch
            if exhausted and ms == 2305:
                assert frames[CanId.COMMAND_RESULT].result == 2
                assert bus.pwm == (250, 0)
            if exhausted and ms >= 2450:
                assert bus.stream.can_receiver.state.message.epoch == last_epoch + 1
            if ms == 2300:
                assert bus.pwm == (250, 0), bus.pwm
            if ms >= 2450:
                assert bus.pwm == (0, 0), bus.pwm
        print(f"PASS REAL bench {cause}")


async def check_qt(binary, executable, counts):
    with running(binary) as bus:
        server = await asyncio.start_server(bus.stream.handle_client, "127.0.0.1", 0)
        async with server:
            env = dict(os.environ, CAN_DO_TEST_PORT=str(server.sockets[0].getsockname()[1]),
                       CAN_DO_TEST_CONTROL="firmware", QT_QPA_PLATFORM="offscreen")
            report = Path(binary).parent / "qt-result.txt"
            proc = await asyncio.create_subprocess_exec(str(executable), "-o", f"{report},txt",
                                                        "backendControlInterop", env=env)
            start = time.monotonic_ns()
            first_ready = None
            try:
                while proc.returncode is None:
                    now = time.monotonic_ns()
                    ms = (now - start) // NS_PER_MS
                    if ms > 20000:
                        raise TimeoutError("Qt integration timed out")
                    if bus.ready and first_ready is None:
                        first_ready = ms
                    steps = (ms - first_ready) // 5 if first_ready is not None else 0
                    cycles, index = divmod(steps, len(counts))
                    count = cycles * counts[-1] + (counts[index - 1] if index else 0)
                    bus.step(ms, count, now_ns=now)
                    await asyncio.sleep(.005)
                result = report.read_text(encoding="utf-8")
                print(result)
                assert proc.returncode == 0 and "PASS   : TcpDashboardCheck::backendControlInterop()" in result
            finally:
                if proc.returncode is None:
                    proc.kill()
                await proc.wait()
                bus.stream.close()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cc", default="gcc")
    parser.add_argument("--trace", type=Path, required=True)
    parser.add_argument("--qt", type=Path)
    args = parser.parse_args()
    counts = list(map(int, args.trace.read_text().splitlines()))
    assert len(counts) == 180 and counts[-1] == 72
    with tempfile.TemporaryDirectory() as work:
        check_default(build(args.cc, Path(work), False))
        print("PASS uncommissioned defaults")
        configured = build(args.cc, Path(work), True)
        for case in ("stop", "gap", "supply", "sensor", "reverse", "timeout"):
            check_scenario(configured, counts, case)
        for case in ("tx", "bus_off", "chatter", "sensor_reset"):
            check_recovery(configured, case)
        for loss in (None, "overrun", "read"):
            check_last_sequence(configured, loss)
        check_command_history(configured)
        for cause in ("STOP", "B1 release", "direction timeout"):
            check_bench_stop(configured, cause)
        if args.qt:
            asyncio.run(check_qt(configured, args.qt.resolve(), counts))


if __name__ == "__main__":
    main()
