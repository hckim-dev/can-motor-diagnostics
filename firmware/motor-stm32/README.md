# 모터 STM32

NUCLEO-F103RB의 PWM·엔코더·전원 계측, 모드·고장 상태, CAN 명령 처리와 FPGA 관측 GPIO를 구현하는 작업 영역입니다.

첫 작업은 모터 전원을 차단한 상태에서 CAN 입력으로 부팅 출력, 허가 소실, 현재 세션과 정지 우선 동작을 확인하는 것입니다. [통신 규격](../../docs/protocol.md)을 참조합니다.

[프로젝트 핀 설정](motor_mcu.ioc), [현행 배선표](../../docs/perfboard-wiring.md#nucleo-f103rb-현재-펌웨어-핀-배정), [CAN 시험 절차](CAN_BENCH.md)를 함께 참고하세요.

## STM32CubeIDE 프로젝트

- 대상 보드는 NUCLEO-F103RB입니다. `motor_mcu.ioc`의 생성 환경은 STM32CubeMX 6.11.0과 STM32Cube FW_F1 V1.8.7입니다.
- STM32CubeIDE에서 **File → Import → Existing Projects into Workspace**를 선택하고 이 디렉터리의 `motor_mcu` 프로젝트를 가져옵니다. **Project → Build Project**로 빌드합니다.
- 로컬 ARM GCC로 펌웨어 빌드 및 링크를 확인했습니다. 보드의 ST-LINK를 연결하고 **Run** 또는 **Debug**로 다운로드합니다.
- CAN은 125 kbit/s Normal 모드입니다. PA11은 CAN RX, PA12는 CAN TX입니다. Jetson의 CAN 인터페이스도 125 kbit/s로 설정하고, 모터 6V를 차단한 상태에서 MOTOR_HELLO(0x700)와 MOTOR_STATE(0x200) 수신을 확인합니다.

## 전원 차단 TEST 준비 상태

| 신호 | NUCLEO-F103RB 핀 | 2026-12-04 확인 상태 |
| --- | --- | --- |
| INA226 SCL / SDA | PB6 / PB7 (I2C1) | 기존 배선 유지. 모터 전원 차단 후 전압은 미측정 |
| 엔코더 A / B | PA0 / PA1 (TIM2) | 기존 배선 유지. FPGA 파형의 도달 여부는 미검증 |
| MODE 입력 | PC2 (CN7-35) | 미연결. 설계 극성은 LOW가 REAL, HIGH가 TEST |
| TEST_READY 출력 | PC0 (CN7-38) → Basys3 JB1 | 미연결. 설계상 HIGH는 시험 준비 완료 |
| DIAG_FAULT 출력 | PC1 (CN7-36) → Basys3 JB2 | 미연결. 설계상 HIGH는 고장 래치 |

PC2가 20 ms 동안 안정되면 모드를 확정합니다. TEST에서는 두 PWM 출력을 억제합니다. 유효한 허가와 안정된 공급 OFF 상태에서 `ARM_TEST`를 수락하고 상태 프레임 송신을 확인한 뒤 PC0을 올립니다. TIM2의 정방향 카운트가 100 ms마다 6~10개인 구간을 5회 연속 관측하면 `TEST_ACTIVE`로 전환합니다. 준비 5초 만료 시 시험을 해제합니다. 활성 상태에서 200 ms 동안 카운트가 변하지 않으면 `FEEDBACK_MISSING`을 래치합니다.

**기본 빌드는 미교정 상태입니다.** INA226의 차단·인가 전압과 안정 시간을 계측한 뒤 `TEST_SUPPLY_OFF_MV`, `TEST_SUPPLY_ON_MV`, `TEST_SUPPLY_STABLE_MS`를 빌드 정의에 함께 지정합니다. PA0/PA1에서 FPGA 정방향 파형에 대한 TIM2 증감을 확인하고 `TEST_FORWARD_SIGN`을 +1 또는 −1로 지정합니다. 네 값이 준비되어야 시험을 시작할 수 있습니다. 실물 `START_REAL`은 미지원이며 NC2 입력이 없는 구성에서는 Qt의 고장 RESET이 잠깁니다.

실물에서는 모터 전원을 차단하고 세 GPIO의 배선·극성부터 확인합니다. 같은 회차에서 PA0/PA1, 두 PWM, PC0/PC1, CAN epoch·고장 비트와 FPGA UART 이벤트를 대조합니다. [시험 기록](HISTORY.md)

### PC 통합 시험 재현

Vivado의 `xvlog`로 프로젝트의 `encoder_ab.v`와 [encoder_trace.v](../../tests/firmware_host/encoder_trace.v)를 컴파일합니다. 같은 임시 디렉터리에서 `xelab firmware_encoder_trace -s firmware_encoder_trace`, `xsim firmware_encoder_trace -runall`을 실행하면 `encoder-counts.txt`가 생성됩니다.

저장소 루트에서 아래 명령을 실행합니다. Windows에서는 Qt Kit의 UCRT64 `bin`을 PATH에 추가합니다. 시험은 pthread를 지원하는 GCC, Python 3.10 이상, 빌드된 Qt 테스트 실행 파일을 사용합니다. 시험용 전압·방향 설정은 호스트 바이너리에만 적용됩니다.

```text
python tests/firmware_host/check_integration.py --trace <encoder-counts.txt 경로> --qt <tcp_dashboard_check.exe 경로>
```
