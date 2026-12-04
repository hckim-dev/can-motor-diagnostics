# CAN DO FPGA 구현 스펙 v1.6

2026-12-04 · 시험 GPIO 및 STM32 PWM 연동 설계

[최종 시스템 설계서 v1.5](CAN_DO_System_Design_v1.5.docx)의 시험 절차를 따른다. Qt의 시험 준비 요청을 받은 Jetson이 CAN으로 STM32에 `ARM_TEST`를 보낸다. STM32가 `TEST_READY`를 올리면 Basys3에서 시나리오를 선택하고 BTNL로 한 회를 시작한다. Basys3는 STM32의 시험용 PWM 듀티와 방향을 읽어 가상 엔코더 A/B를 출력한다. USB-UART는 FPGA 결과를 Jetson으로 보내는 데 사용한다.

이 문서는 [FPGA 구현 스펙 v1.5](FPGA_구현_스펙_v1.5.md)의 UART 시작·중단 및 기본 배치 조작을 개정한다. [v1.4](FPGA_구현_스펙_v1.4.md)의 이벤트 형식, DIAG 계측, FND 규격과 v1.5의 단독 파형 관측은 아래 변경 범위 밖에서 적용한다. 이 문서의 PWM 경로와 한 회 실행은 구현 명세이며, 현재 FPGA Top은 버튼으로 고정 파형 배치를 실행한다. [현재 FPGA 구현](../fpga/README.md)

## 1. 신호 경로와 모터 차단 조건

```mermaid
flowchart LR
    Qt -->|시험 준비| Jetson
    Jetson -->|CAN ARM_TEST / STOP| MCU["모터 STM32"]
    MCU -->|GPIO TEST_READY / DIAG_FAULT| FPGA[Basys3]
    MCU -->|시험용 PWM 정방향 / 역방향| FPGA
    Board["Basys3 스위치 / 버튼"] -->|시나리오 선택 / 시작 / 중단| FPGA
    FPGA -->|엔코더 A / B| MUX["REAL / TEST MUX"]
    MUX -->|TEST 선택 시 FPGA 파형| MCU
    FPGA -->|USB-UART 시험 이벤트| Jetson
```

| 신호 | STM32 또는 상대 단자 | Basys3 단자 | 용도 및 상태 |
| --- | --- | --- | --- |
| `TEST_READY` | PC0 / CN7-38 출력 | JB1 / A14 입력 | HIGH는 `TEST_ARMED` 또는 `TEST_ACTIVE`에서 시작·실행을 허가한다. 정상 기준 파형 확인은 CAN의 `TEST_ACTIVE`로 별도 검증한다. |
| `DIAG_FAULT` | PC1 / CN7-36 출력 | JB2 / A16 입력 | HIGH는 STM32 고장 래치다. FPGA는 주입 후 첫 상승을 계측한다. |
| `test_pwm_fwd`, `test_pwm_rev` | 별도 시험용 PWM 출력 2개 제안. STM32 핀·타이머 미확정 | LVCMOS33 입력 2개. Pmod 번호·XDC 핀 미확정 | MDD3A로 향하는 모터 구동 PWM과 전기적으로 분리된 시험 신호다. |
| `enc_a`, `enc_b` | MUX를 거쳐 PA0 / PA1의 TIM2 엔코더 입력 | JA1 / J1, JA2 / L2 출력 | TEST 위치에서 FPGA 파형을 STM32에 전달한다. |
| `uart_tx` | Jetson의 Basys3 USB 직렬 포트 | 보드 USB-UART 브리지 / A18 | `115200 8N1` 이벤트 송신. [통신 규격](protocol.md) |

현행 펌웨어는 TEST에서 MDD3A 구동용 `M1A`(PA6/TIM3_CH1)와 `M1B`(PA7/TIM3_CH2)를 모두 LOW로 유지한다. 이 두 핀을 FPGA에 그대로 분기하면 A/B를 움직일 비영(0보다 큰) 듀티를 받을 수 없고, STM32의 정상 기준 확인도 완료되지 않는다. [STM32 TEST 준비 상태](../firmware/motor-stm32/README.md) · [구동 PWM 핀과 설정](../firmware/motor-stm32/motor_mcu.ioc)

v1.6의 구현 제안은 **모터 6V 공급을 끄고 M1A/M1B를 LOW로 유지한 채, STM32가 FPGA 전용 시험용 PWM을 별도 핀으로 출력**하는 방식이다. STM32는 `ARM_TEST` 수락 뒤 `TEST_ARMED` 단계에서 기준 PWM을 공급해야 한다. PWM을 `TEST_ACTIVE` 이후에만 시작하면 STM32가 `TEST_ACTIVE`에 진입하는 데 필요한 A/B가 없어 양쪽이 대기한다. TEST 이탈, STOP, 준비 만료 또는 고장 시 STM32는 시험용 PWM을 LOW로 내린다. 공급 차단과 MUX 전환은 기존 지그·STM32 절차로 수행하며 FPGA는 시험 파형과 계측만 담당한다.

READY·DIAG의 표는 현행 핀 배정이며 실물 연결은 미검증이다. XDC와 실제 보드의 핀 연결, 3.3 V 논리 레벨, 신호 공통 GND, 리셋·부분 전원 상태의 기본값을 확인한 뒤 연결한다. 새 시험용 PWM 핀은 보드의 가용 타이머 채널과 Pmod 충돌을 확인한 후 확정한다.

## 2. 기능 모듈과 연결

| 모듈 | 받는 신호 | 내보내는 신호와 연결 |
| --- | --- | --- |
| `input_conditioner` / `board_controls` | `TEST_READY`, `DIAG_FAULT`, SW14·SW13·SW12, BTNL·BTNR | 동기화한 READY·DIAG를 `scenario_ctrl`과 `diag_capture`에 전달한다. 모드, 선택값과 버튼 1회 펄스는 `scenario_ctrl`로 보낸다. |
| PWM 입력 계측기 (신규) | `test_pwm_fwd`, `test_pwm_rev`, 시스템 클록 | 입력을 채널별 2단 동기화하고 한 주기의 HIGH 시간·전체 시간을 센다. 안정된 듀티와 방향, 계측 유효 여부를 전달한다. |
| 엔코더 속도 모델 (신규 기능) | 계측한 듀티·방향·유효 여부, 시험 프로파일 | `encoder_ab`가 사용할 x4 전이율과 방향을 계산한다. 기준 전이율 유효 여부를 `scenario_ctrl`에 전달한다. |
| `scenario_ctrl` / `timebase` | READY·DIAG, 선택·시작·중단, 전이율 유효 여부, 시간 기준 | 파형 실행·고정·재개를 `encoder_ab`에 지시한다. 시작·주입·종료 이벤트와 시각을 계측·전송 경로로 보낸다. |
| `encoder_ab` | 전이율·방향, 실행·고정·재개 제어 | 한 번에 한 비트씩 A/B를 전이시켜 MUX를 통해 STM32에 전달한다. GAP 복귀 전이는 `scenario_ctrl`에서 확인할 수 있게 한다. |
| `diag_capture` / UART 전송 경로 | `INJECT` 시각, 동기화된 DIAG, 회차 이벤트 | 첫 DIAG 상승과 지연을 기록한다. 이벤트는 `event_scheduler` → `event_fifo` → `frame_encoder` → `uart_tx`로 보낸다. |

## 3. PWM을 엔코더 A/B로 변환하는 규칙

1. 채널별 연속 상승 에지 사이에서 `period_ticks`를 세고, 그 주기의 하강 에지까지 `high_ticks`를 센다. 같은 주기의 두 값을 사용해 `duty = high_ticks / period_ticks`를 계산한다. PWM 반송파 주파수는 입력 유효성 검사에 사용하고, 엔코더 전이율은 듀티를 속도 모델에 넣어 결정한다.
2. 시험용 PWM은 정방향·역방향 채널 중 한 채널만 활성화한다. 두 채널이 모두 LOW이면 정지로 해석하고 A/B의 마지막 위상을 유지한다. 두 채널 동시 활성, 허용 주기 밖 신호, HIGH 고착 및 활성 채널 갱신 시간 초과에는 유효 전이율을 제공하지 않는다. 초기 시험 프로파일은 계측 가능한 `0 < duty < 100%` 범위를 사용한다. 주기 범위, 최소 펄스 폭과 갱신 타임아웃은 실제 시험용 PWM 설정에 맞춰 확정한다. LOW 고착과 단선은 이 신호만으로 구분하기 어려우므로 활성 시험에서 기준 파형이 사라지면 근거 부족으로 기록한다.
3. 듀티에서 속도로 가는 관계는 시험 프로파일로 정한다. 초기 통합용 기준은 **정방향 A/B 20 cycle/s = x4 80 count/s**다. 기준 듀티를 포함해 여러 듀티에서 다른 전이율을 내도록 매핑을 정하고 예상값과 대조한다. 실측 RPM으로 매핑할 때는 같은 축의 `counts_per_rev_x4`를 교정한 뒤 `전이율[count/s] = |RPM| × counts_per_rev_x4 / 60`을 사용한다. 엔코더 A/B 한 주기는 x4 전이 4개다. 기준 듀티·구간별 속도 값·보간 방식은 팀에서 확정한다.
4. 정방향 A/B는 `00 → 01 → 11 → 10 → 00`, 역방향은 역순이다. 출력 단계는 전이율에 맞춰 위상을 한 칸씩 이동시키고, 듀티 변경에도 현재 위상을 이어 간다. 초기 통합 시험은 정방향만 사용한다. 역방향·방향 전환은 별도로 MCU TIM2의 계수 부호와 출력 연속성을 검증한 뒤 시험에 포함한다.

## 4. 조작과 회차 순서

| 조작 | v1.6 동작 |
| --- | --- |
| SW14 OFF | STM32 연동 시험이다. SW13·SW12로 한 시나리오를 선택한다. `01`은 NORMAL, `10`은 NO_EDGE, `11`은 GAP_500, `00`은 대기다. |
| BTNL | `TEST_READY=1`, `DIAG_FAULT=0`, 유효한 정방향 기준 PWM, 선택 시나리오와 새 버튼 눌림이 확인되면 한 회를 실행한다. 재누름과 실행 중 스위치 변경은 현재 회차에 영향을 주지 않는다. |
| BTNR | Basys3 파형을 로컬에서 중단한다. 열린 회차에는 ABORT를 보낸다. MCU STOP은 Qt → Jetson → CAN으로 별도 요청한다. |
| SW14 ON | 유휴 상태에서 FPGA 단독 파형 관측으로 진입한다. 모터 공급을 차단하고 JA A/B를 MUX·STM32에서 분리한 뒤 v1.5의 고정 파형을 관측한다. |

1. 지그를 TEST에 두고 모터 공급 OFF, 구동 PWM LOW를 확인한다. Qt에서 시험 준비를 요청하고 Jetson은 CAN으로 `ARM_TEST(argument=0)`를 전송한다.
2. STM32가 `TEST_ARMED`가 된 뒤 READY와 기준 PWM을 제공한다. FPGA는 BTNL로 회차를 수락하면 시나리오를 고정하고 `BASELINE_START`를 보낸다. MCU가 ARM 수락부터 5초 이내에 정방향 6~10 count/100 ms를 5회 연속 확인하도록 READY를 확인한 뒤 지체 없이 시작한다.
3. FPGA는 기준 A/B를 1초간 출력한 뒤 관측을 시작한다. Jetson은 CAN `TEST_ACTIVE`와 FPGA 이벤트를 같은 회차로 연결한다. 기준 PWM·기준 파형이 성립하지 않으면 고장 주입 결과를 판정할 수 없다.
4. 회차가 끝나면 Qt에서 STOP을 요청하고 래치된 고장이 있으면 RESET한다. 다음 회차는 READY LOW와 새 상승, 버튼 해제 후 새 눌림을 확인한 뒤 수락한다.

## 5. 고장 주입과 결과 보고

| 시나리오 | 1초 baseline 이후 출력 | 확인할 결과 |
| --- | --- | --- |
| NORMAL | 실시간 PWM 대응 전이를 2초간 관측한다. END 뒤에도 READY가 유지되는 동안 정상 전이를 계속한다. | `TEST_ACTIVE` 유지, DIAG LOW, 고장 비트 0 |
| NO_EDGE | 마지막 A/B 레벨을 1초간 고정한다. | `FEEDBACK_MISSING`, FAULT, DIAG 상승과 응답 시간 |
| GAP_500 | 마지막 A/B 레벨을 500 ms간 고정한 뒤 인접 위상으로 전이를 재개하고, 남은 500 ms를 관측한다. | 누락 고장, A/B 복귀, 복귀 후에도 RESET 전까지 고장 래치 유지 |

- NO_EDGE·GAP_500의 `t0`는 고정이 시작된 시각이다. 주입 후 동기화된 첫 DIAG 상승을 `t1`로 기록하고 `latency_us = t1 - t0`을 보낸다. 정상 회차에서는 INJECT가 관측 시작을 나타낸다. MCU 누락 기준 200 ms와 FPGA 응답 허용 초기값 300 ms는 [시스템 설계서 v1.5](CAN_DO_System_Design_v1.5.docx)를 따른다. GAP의 500 ms는 고정 구간이며, 실제 마지막 에지부터 복귀 에지까지의 간격은 직전 전이율에 따라 달라진다.
- READY 하강과 DIAG 상승이 가까우면 DIAG를 우선 캡처한다. DIAG가 아직 없으면 최대 2 ms 동안 입력 동기화 순서 차이를 흡수한다. 기대 DIAG와 함께 READY가 내려간 회차는 예정된 관측을 마친다. DIAG 없이 READY가 내려가거나 BTNR로 중단하면 ABORT를 기록한다. Jetson은 CAN과 UART 근거를 대조해 사용자 중단과 계측 근거 부족을 구분한다.
- 계측기가 PWM 정지 또는 오류를 확정하면 새 A/B 전이를 억제한다. 열린 회차에서 기준 파형이 소실되면, 기대 고장과 동반된 중단인지 판별할 수 있도록 DIAG·READY와 같은 2 ms 판정 창으로 분류한다. 기대 고장에 따른 소실로 확인된 경우 아래 복귀 규칙을 적용한다. 그 외에는 회차를 중단하고 ABORT와 무효 상태를 기록한다.
- **GAP 복귀용 PWM 값 보존**은 v1.6 구현 제안이다. 주입 직전 유효했던 전이율과 방향을 회차 내에 보관한다. 고장에 따른 DIAG와 READY 하강으로 시험용 PWM이 함께 꺼져도, GAP 회차는 이 값으로 최대 500 ms의 복귀 관측 구간만 재생한다. 새 READY를 기다리는 상태나 다음 회차에서는 사용하지 않는다. 로컬 중단·리셋이 감지되면 즉시 폐기한다. END 전에는 재개된 실제 전이를 확인하고, 그렇지 않으면 유효한 복귀로 보고하지 않는다. 고장 뒤에는 READY가 이미 LOW일 수 있으므로 FPGA 단독으로 후속 CAN STOP을 감지할 수 없으며, PWM과 모터 출력 억제는 STM32·지그가 담당한다.
- `BASELINE_START`, `INJECT`, `DIAG_EDGE`, `END`, `ABORT`, `STATUS`의 22바이트 USB-UART 형식과 CRC·시퀀스 규격은 유지한다. Jetson은 GAP의 END 뒤 최대 500 ms 동안 같은 TEST 세션의 새 CAN 상태·고장 보고를 수집해 래치 유지 여부를 확인한다. GPIO·재개 전이·CAN 근거가 부족하면 해당 결과를 `INCONCLUSIVE`로 처리한다. [FPGA 통신 규격](protocol.md)

## 6. 구현 및 검증 기준

| 검증 항목 | 합격 기준 |
| --- | --- |
| 시작 허가 | READY LOW에서 BTNL을 눌러도 A/B 전이와 회차 시작 이벤트가 없다. 기준 PWM이 유효한 회차에서 해당 시나리오가 한 번만 시작된다. |
| PWM 계측·A/B 출력 | 기준 듀티는 정방향 20 cycle/s와 x4 6~10 count/100 ms를 만족한다. 반송파는 같고 듀티가 다른 입력 두 개에 대해 프로파일의 전이율이 각각 나오며, A/B에는 두 비트가 동시에 바뀌는 전이가 없다. |
| 정지·비정상 PWM | 두 채널 LOW에서는 출력 위상이 고정된다. 두 채널 동시 활성, HIGH 고착 및 범위 밖 입력은 유효 기준으로 채택하지 않는다. 진행 중 기준이 무너지면 유효 고장 주입으로 판정하지 않는다. |
| 세 시나리오 | NORMAL은 END 뒤에도 READY가 HIGH이면 A/B가 계속된다. NO_EDGE는 고정 구간과 DIAG 지연을 확인한다. GAP_500은 500 ms 고정 후 복귀, PWM을 끈 경우의 보존값 재생 범위, 복귀 뒤 MCU 고장 래치를 확인한다. |
| 실물 지그 | 모터 공급 OFF와 PA6·PA7 LOW를 계측한다. 시험용 PWM, MCU PA0·PA1, PC0·PC1, CAN 상태 및 FPGA UART 이벤트를 같은 회차에서 대조한다. |

시험용 PWM 핀·타이머와 주기·듀티 범위, 엔코더 전이율 프로파일, GAP 복귀 정책은 구현 전 팀과 확인한다. v1.6 RTL·XDC·STM32 변경, 시뮬레이션 및 실물 계측은 미실행이다.
