# 모터 STM32

NUCLEO-F103RB의 PWM·엔코더·전원 계측, 모드·고장 상태, CAN 명령 처리와 FPGA 관측 GPIO를 구현하는 작업 영역입니다.

첫 작업은 모터 전원을 차단한 상태에서 CAN 입력으로 부팅 출력, 허가 소실, 현재 세션과 정지 우선 동작을 확인하는 것입니다. [통신 규격](../../docs/protocol.md)을 참조합니다.

프로젝트를 추가할 때 도구 버전과 빌드·다운로드 방법을 이 문서에 기록합니다. 빌드에 필요한 프로젝트 설정·소스·링커 파일을 함께 추적합니다.

## STM32CubeIDE 프로젝트

- 대상 보드는 NUCLEO-F103RB입니다. `motor_mcu.ioc`의 생성 환경은 STM32CubeMX 6.11.0과 STM32Cube FW_F1 V1.8.7입니다.
- STM32CubeIDE에서 **File → Import → Existing Projects into Workspace**를 선택하고 이 디렉터리의 `motor_mcu` 프로젝트를 가져옵니다. **Project → Build Project**로 빌드합니다.
- 로컬 ARM GCC로 펌웨어 빌드 및 링크를 확인했습니다. 보드의 ST-LINK를 연결하고 **Run** 또는 **Debug**로 다운로드합니다.
- CAN은 125 kbit/s Normal 모드입니다. PA11은 CAN RX, PA12는 CAN TX입니다. Jetson의 CAN 인터페이스도 125 kbit/s로 설정하고, 모터 6V를 차단한 상태에서 MOTOR_HELLO(0x700)와 MOTOR_STATE(0x200) 수신을 확인합니다.

TIM3_CH1(PA6)과 TIM3_CH2(PA7)는 모터 PWM을 출력합니다. TIM4는 TI1과 TI2를 모두 사용하는 엔코더 모드이며 HAL의 1 ms 시간 기준은 TIM1입니다.

## 전원 차단 TEST 준비 상태

| 신호 | NUCLEO-F103RB 핀 | 2026-12-04 확인 상태 |
| --- | --- | --- |
| INA226 SCL / SDA | PB8 / PB9 (I2C1 Remap) | 배선 확인 필요. 모터 전원 차단 후 전압은 미측정 |
| 엔코더 A / B | PB6 / PB7 (TIM4_CH1 / CH2) | 배선 확인 필요. FPGA 파형의 도달 여부는 미검증 |
| MODE 입력 | PC2 (CN7-35) | 미연결. 설계 극성은 LOW가 REAL, HIGH가 TEST |
| TEST_READY 출력 | PC0 (CN7-38) → Basys3 JB1 | 미연결. 설계상 HIGH는 시험 준비 완료 |
| DIAG_FAULT 출력 | PC1 (CN7-36) → Basys3 JB2 | 미연결. 설계상 HIGH는 고장 래치 |

PC2가 20 ms 동안 안정되면 모드를 확정합니다. TEST에서는 두 PWM 출력을 억제합니다. 유효한 허가와 안정된 공급 OFF 상태에서 `ARM_TEST`를 수락하고 상태 프레임 송신을 확인한 뒤 PC0을 올립니다. TIM4의 정방향 카운트가 100 ms마다 6~10개인 구간을 5회 연속 관측하면 `TEST_ACTIVE`로 전환합니다. 준비 5초 만료 시 시험을 해제합니다. 활성 상태에서 200 ms 동안 카운트가 변하지 않으면 `FEEDBACK_MISSING`을 래치합니다.

**기본 빌드는 미교정 상태입니다.** INA226의 차단·인가 전압과 안정 시간을 계측한 뒤 `TEST_SUPPLY_OFF_MV`, `TEST_SUPPLY_ON_MV`, `TEST_SUPPLY_STABLE_MS`를 빌드 정의에 함께 지정합니다. PB6/PB7에서 FPGA 정방향 파형에 대한 TIM4 증감을 확인하고 `TEST_FORWARD_SIGN`을 +1 또는 −1로 지정합니다. 네 값이 준비되어야 시험을 시작할 수 있습니다. 실물 `START_REAL`은 미지원이며 NC2 입력이 없는 구성에서는 Qt의 고장 RESET이 잠깁니다.

실물에서는 모터 전원을 차단하고 세 GPIO의 배선·극성부터 확인합니다. 같은 회차에서 PB6/PB7, 두 PWM, PC0/PC1, CAN epoch·고장 비트와 FPGA UART 이벤트를 대조합니다. [시험 기록](HISTORY.md)

### FPGA 파형의 CASE 판별과 Jetson 수신

기본 빌드는 CAN 통합 모드이다. 기존 파란 버튼 PWM 단독 시험은 별도 빌드에서 `MOTOR_BUTTON_SCENARIO=1`로 선택한다. TEST 준비 조건을 만족하고 `ARM_TEST`를 수락하면 첫 정방향 전이부터 시간을 센다. 정방향 20 A/B cycle/s는 TIM4 x4에서 80 count/s이다.

| 값 | 결과 | STM32 관측 조건 |
| --- | --- | --- |
| 1 | CASE1_NORMAL | 기준 1초와 후속 2초 동안 정상 계수 |
| 2 | CASE2_NO_EDGE | 정상 기준 뒤 1초 이상 무전이 |
| 3 | CASE3_GAP_500 | 450~550 ms 무전이 후 정상 방향으로 약 100 ms 연속 계수 |
| 4 | INCONCLUSIVE | 기준 미확보, 비정상 방향·속도, 40 ms 초과 관측 공백, 시험 중단 등 |

`0x090`은 기존 200 ms 피드백 누락 고장을 보고한다. 예상 누락 고장에서도 MCU의 출력 차단과 고장 래치는 유지하며, 수동 파형 관측만 계속한다. FPGA는 CASE3에서 READY가 내려간 뒤에도 복귀 파형을 내보내야 한다. TEST 이탈 시 해당 회차의 관측과 대기 송신을 종료한다.

MCU가 보내는 표준 CAN 데이터 프레임 `0x213`은 DLC 8, 리틀엔디언이다. 바이트 0~3은 ARM 시점 epoch, 4는 ARM 명령 시퀀스, 5는 위 결과값, 6~7은 관측한 무전이 시간(ms)이다. 정상 또는 간격 측정 전 중단은 0이다. TEST에서 송신 실패 시 다음 상태 송신 때 재시도한다. 수신 측은 epoch와 시퀀스 조합으로 같은 회차를 식별한다.

```sh
python3 jetson_can_bench.py can0 monitor
gcc -std=c11 -Wall -Wextra -Werror -ICore/Inc tests/test_waveform.c Core/Src/test_waveform.c -o test_waveform_check
./test_waveform_check
```

예시 `213#010001000503F401`은 epoch 0x00010001, 명령 5, CASE3, 관측 간격 500 ms이다. 모니터는 수동 수신용이다. 공식 TEST 시작에는 기존 운전 허가와 ARM 명령이 필요하다.

### 기존 전원 차단 PC 통합 시험 재현

[기존 통합 시험 버전](https://github.com/hckim-dev/can-motor-diagnostics/tree/5e5e49d5bfea9f1126cecc5ae1b8a3824848e625/tests/firmware_host)에서 Vivado의 `xvlog`로 `encoder_ab.v`와 `encoder_trace.v`를 컴파일합니다. 같은 임시 디렉터리에서 `xelab firmware_encoder_trace -s firmware_encoder_trace`, `xsim firmware_encoder_trace -runall`을 실행하면 `encoder-counts.txt`가 생성됩니다.

저장소 루트에서 아래 명령을 실행합니다. Windows에서는 Qt Kit의 UCRT64 `bin`을 PATH에 추가합니다. 시험은 pthread를 지원하는 GCC, Python 3.10 이상, 빌드된 Qt 테스트 실행 파일을 사용합니다. 시험용 전압·방향 설정은 호스트 바이너리에만 적용됩니다.

```text
python tests/firmware_host/check_integration.py --trace <encoder-counts.txt 경로> --qt <tcp_dashboard_check.exe 경로>
```
