# Jetson CAN 벤치 예제 실행

STM32에 이 프로젝트의 Normal 모드 펌웨어를 올리고 Jetson의 CAN 인터페이스를 **125 kbit/s**로 연결한다. 아래 명령은 저장소의 `firmware/motor-stm32` 폴더에서 실행한다. 인터페이스 이름이 다르면 `can0`를 바꾼다.

## 전류와 전압부터 확인

```bash
ip -details link show can0
python3 jetson_can_bench.py can0 monitor
```

모니터는 `0x211`에서 전류(mA), 전압(mV), 순번, 측정값 경과 시간(10 ms 단위)을 읽는다. 센서 유효 비트가 꺼진 값은 `invalid`로 표시한다.

## 전진·후진·정지 시험

**별도의 프로젝트 송신원이 유효한 `0x080 OP_PERMIT`을 주기적으로 보내고 있어야 한다.** 이 예제 스크립트는 `0x600` 방향 프레임을 보내며 운전 허가 프레임은 생성하지 않는다.

1. 다른 터미널에서 `python3 jetson_can_bench.py can0 forward`를 실행한다. 센서값이 유효하고 B1이 2초 이상 해제되어 있으며 TIM2 카운트가 500 ms 이상 변하지 않은 상태에서 B1을 눌러 전진을 요청한다.
2. B1을 놓고 `Ctrl+C`로 송신을 종료한다. 별도 정지 명령은 `python3 jetson_can_bench.py can0 stop`이다.
3. 모터가 정지한 뒤 `python3 jetson_can_bench.py can0 reverse`를 실행하고 B1 조건을 다시 만족시켜 후진을 요청한다.

## 코드에서 보는 송수신

- Jetson의 `send()`는 `struct.pack("<BBH", 0xA5, direction, sequence)`로 4바이트를 만든다. 방향은 정지 0, 전진 1, 후진 2이며 스크립트는 전진·후진 프레임을 약 50 ms마다 보낸다.
- STM32의 `CAN_Com_Run()`은 FIFO0에서 ID·길이·방향·순번을 확인하고, 운전 허가를 충족하면 PWM 태스크에 방향을 전달한다.
- STM32의 `sendElectric()`이 INA226 전류·전압을 `0x211`에 넣고, Jetson의 `ELECTRIC = struct.Struct("<HhHBB")`가 같은 바이트 순서로 읽는다.
