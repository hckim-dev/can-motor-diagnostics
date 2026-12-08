# FPGA

Basys3의 A/B 시험 파형, `TEST_READY`·`DIAG_FAULT` 관측, USB-UART 이벤트 전송을 구현하는 작업 영역입니다.

## 발표용 NO_EDGE 파형 생성

Windows PowerShell에서 Vivado, Python의 Matplotlib, FFmpeg를 준비합니다. `ffmpeg`는 PATH에 있어야 합니다. 저장소 루트에서 설치 경로에 맞춰 실행합니다.

```powershell
./fpga/no-edge-video/generate.ps1 -VivadoBin 'C:/AMDDesignTools/2026.1/Vivado/bin'
```

`.local/no-edge-video/fpga-waveform/`에 6초짜리 MP4, 정지 PNG와 원본 CSV가 생성됩니다. 한글 글꼴을 바꾸려면 `-Font`에 글꼴 파일 경로를 지정합니다. 영상은 실측 프로파일 ROM을 사용하는 Basys3 로컬 모드의 RTL 시뮬레이션이며, 2초 주입 전후를 확대합니다. 테스트벤치는 전이가 없는 클록 구간을 건너뛰고 각 전이와 2초 HOLD, 7초 종료를 확인합니다.

## pwm.csv 실측 파형 재생

현재 SW14 ON의 로컬 모드는 측정 원본 `pwm.csv`의 PB3(SCLK)=A, PB4(MISO)=B를 재생합니다. 원본 CSV는 Git 업로드에서 제외하고, 합성에 필요한 ROM은 소스와 함께 제공합니다. 사용자가 측정 조건을 PWM 25로 2초, PWM 75로 5초라고 확인했습니다. 이 값은 모터를 측정할 때의 구동 조건이며, FPGA가 모터 드라이버에 PWM을 출력한다는 뜻은 아닙니다.

| SW14 | SW13 | SW12 | BTNL 실행 시 동작 |
|---|---|---|---|
| ON | OFF | ON | NORMAL: 원본 7초 구간의 A/B 재생 후 00 복귀 |
| ON | ON | OFF | NO_EDGE: 같은 파형을 2초 재생 후 A/B 레벨 고정, 7초에 00 복귀 |
| ON | ON | ON | GAP_500: 2초에 레벨 고정, 2.5초에 다음 실측 전이로 복귀, 7.5초에 00 복귀 |
| ON | OFF | OFF | 대기 |

SW15 ON→OFF로 리셋하고 SW14 및 선택 스위치를 설정한 뒤 BTNL을 새로 누릅니다. BTNR 또는 SW14 OFF로 중단합니다. 출력은 기존 JA1=A, JA2=B입니다. 모터 전원을 차단하고 STM32/MUX에서 A/B를 분리한 뒤 로직 분석기로 먼저 검증합니다. 로컬 모드는 READY·DIAG 판정과 UART 회차 이벤트를 만들지 않으며 STATUS는 계속 나옵니다. **SW14 OFF의 기존 STM32 배치 시험은 20 Hz 준비·시험 파형을 그대로 사용합니다.**

캡처는 8.816640초이며 첫 A/B 전이 시각 0.180806375초를 재생 0으로 정했습니다. 그때 A/B=00이고, 이후 7초 안의 26,655개 전이를 100 MHz ROM으로 재생합니다. 전이 시각은 원점 기준 절대 시간을 가장 가까운 10 ns로 반올림하므로 오차는 최대 5 ns이며 누적 반올림을 하지 않습니다. 초기 무전이와 7초 이후의 관성 정지 구간은 재생하지 않습니다. 원본 CSV는 수정하지 않았습니다.

**PWM 명령 채널은 기록되지 않아 실제 듀티 전환 시각은 확인할 수 없습니다.** 따라서 재생 2초 지점은 사용자 조건에 맞춘 시나리오 경계이며 실제 PWM 명령 시각과 동일하다고 주장하지 않습니다. PWM-엔코더 시간 관계까지 교정하려면 다음 캡처에 PWM 명령 또는 전환 마커도 기록해야 합니다. 측정 A/B 방향은 기존 기본 파형과 반대입니다. 채널을 바꾸거나 펄스를 제거하지 않았으므로 STM32의 정방향 기준을 적용할 때는 별도 대조가 필요합니다.

GAP에서는 재생 시간을 멈췄다가 다음 원본 전이를 즉시 출력하고 이어갑니다. 따라서 관측 에지 간격은 마지막 원본 전이부터 주입 시점까지의 시간 + 500 ms이며, 전체 종료는 7.5초입니다. 원본 끝까지 도달하면 마지막 레벨을 유지하고 자동 반복하지 않습니다.

ROM과 출처·측정 조건을 기록한 로컬 `pwm_profile.json`은 원본을 `fpga/pwm.csv`에 놓은 후 다음 명령으로 재생성합니다. CSV와 로컬 manifest는 업로드에서 제외합니다. 원본이 없더라도 제공된 `pwm_profile.mem`으로 합성·RTL 검사는 가능하며, Python의 원본 전이 대조 검사만 SKIP합니다. Vivado에서는 저장소의 ROM 등록을 유지하고 새 bitstream을 생성해야 합니다. 100 MHz Basys3용 프로파일입니다.

```powershell
python fpga/build_pwm_profile.py
python -m unittest discover -s fpga -p test_pwm_profile.py
```

`tb_captured_encoder`는 모든 실측 전이와 HOLD/RESUME/종료를 검사하며, `tb_local_profile`은 Top 출력 선택과 2초/7초/500ms/7.5초 제어 경계를 검사합니다. 긴 유휴 시간은 테스트벤치에서 카운터만 건너뛰며 전이 전후 클록을 확인합니다. 실시간 7초 전체를 모든 100 MHz 클록으로 시뮬레이션한 결과는 아닙니다.

이 실측 버전은 Vivado 2021.2에서 Basys3 합성·배치·배선을 통과했습니다. 내부 100 MHz 타이밍 WNS=0.771 ns, WHS=0.061 ns이며 Block RAM은 34/50개를 사용합니다. DRC 오류는 0건이나 비동기 reset_sync가 BRAM 제어에 도달한다는 REQP-1839 경고 20건과 보고 개수 제한 경고 1건이 있습니다. 기존 UART FIFO와 새 ROM 모두에 해당하며 리셋 구조는 이번 범위에서 변경하지 않았습니다. 외부 I/O 지연·리셋 시 동작·실제 출력 파형은 별도 검증 대상입니다.

`can_do_encoder_test.srcs/sources_1/new/fpga_test_core.v`는 UART 명령 수신 프로토콜과 분리된 시험 실행 코어 초안입니다. NORMAL → NO_EDGE → GAP_500 상태 흐름, A/B 출력, DIAG 상승 시각 측정, 22바이트 UART 이벤트 전송을 포함합니다. `batch_start`·`batch_stop`은 추후 확정되는 UART 파서가 연결할 펄스 인터페이스입니다. 현재 저장된 Vivado `top.v`/XPR에는 아직 연결되지 않았으므로 보드 bitstream 완료를 뜻하지 않습니다.

축소 시간 시뮬레이션은 `can_do_encoder_test.srcs/sim_1/new/tb_fpga_test_core.v`에서 수행하도록 추가했습니다. Vivado 2020.2의 `xvlog`/`xelab` 정적 컴파일은 확인했으며, 현재 실행 환경에서 XSim 실행 파일 생성이 실패해 파형 동작 결과는 미확인입니다.

현재 보드 Top은 위 별도 코어 대신 기존 `scenario_ctrl`, `encoder_ab`, `diag_capture`와 검증된 이벤트 UART 파이프라인을 연결합니다. [FPGA 통신 규격](../docs/protocol.md)과 [UART 예제](../tests/fixtures/fpga-uart-1.0.hex)를 참조합니다.


## 설계 문서

- [FPGA 파형·UART·FND 기본 규격 v1.4](../docs/FPGA_구현_스펙_v1.4.md)
- [FPGA 보드 조작·로컬 관측 절차 v1.5](../docs/FPGA_구현_스펙_v1.5.md)
- [FPGA 모듈 구조 및 포트](FPGA_모듈구조.md)
- [FPGA 모듈 연결도](FPGA_모듈_연결도.svg)
- [시스템 설계 v1.5](../docs/CAN_DO_System_Design_v1.5.docx)
- [시험 지그 완성 예상도와 구매 목록](../docs/assets/motor-test-jig-overview-v2.png)

## 인수인계

- 자동 시험은 Jetson의 UART 명령으로 시작하며 NORMAL → NO_EDGE → GAP_500 순서다. 시나리오 사이에는 이전 회차 마감 확인, STM32 STOP, 필요 시 RESET, 새 ARM_TEST와 TEST_READY 상승이 필요하다. UART 명령 프레임과 중단·재시작·중복 처리 규격은 미확정이다. 구현 스펙 v1.4의 수동 시작·선택 부분은 변경 전 설계다. 최신 포트·흐름은 모듈 구조와 연결도를 따른다.
- [Vivado 프로젝트](can_do_encoder_test/can_do_encoder_test.xpr)는 Basys3 `xc7a35tcpg236-1`과 저장소 XDC를 사용한다. 보드 Top의 입력·시험 제어·A/B·DIAG·이벤트 UART·FND가 연결되어 있다. UART 명령 파서는 미구현이며 아래 버튼 배치 시험으로 대체한다. 실물 보드 검증은 미실행이다.
- 지그 구매처는 디바이스마트와 쿠팡으로 제한한다. 지그 이미지 기준 배송비 포함 기본 예산은 44,980원이며, 멀티미터를 추가하면 49,380원이다. 실제 조립과 출고 일정은 확인 전이다.

## FND와 이벤트 USB-UART 통합

[Vivado 프로젝트](can_do_encoder_test/can_do_encoder_test.xpr)의 `top`이 기존 `fnd_controller`, 이벤트 FIFO, 22바이트 프레임 조립기와 UART 송신기를 직접 연결합니다.

```text
top
  ├─ board_controls → scenario_ctrl → encoder_ab → enc_a / enc_b
  ├─ timebase → scenario_ctrl / encoder_ab / diag_capture
  ├─ input_conditioner → scenario_ctrl / diag_capture
  ├─ scenario_ctrl / diag_capture → event_scheduler
  │                                └─ event_uart_pipeline → event_fifo → frame_encoder → uart_tx
  └─ fnd_controller
```

이벤트는 `event_valid && event_ready`인 클록에 저장됩니다. BASELINE_START / INJECT / DIAG_EDGE / END / ABORT를 실제 시험 상태와 계측값으로 송신합니다. 작은 선행 큐가 같은 클록의 이벤트를 보존하며 INJECT → DIAG → END 순서를 유지합니다. END의 시나리오는 다음 회차로 전환되어도 이전 회차 값으로 보존합니다. NORMAL은 파형을 유지하면서 INJECT로 관측 시작을 알립니다. 중단 버튼은 열린 회차에만 ABORT를 보냅니다.

부팅 직후와 이후 100ms 주기로 STATUS를 송신합니다. 시험 이벤트가 대기 중이면 STATUS 요청 하나를 유지하고, 송신할 때 최신 상태를 담습니다. 열린 회차가 없을 때는 phase와 scenario를 0으로 보고하고 마지막 run_seq를 유지합니다.

FND 상태는 `0=S`, `1=P`, `2=r`, `3=d`입니다. FIFO overflow는 `E001`, 상위 시험 제어기의 `invalid`는 `E002`로 표시합니다. 두 오류가 동시에 있으면 `E001`이 우선이며, 이후 수락되는 UART 이벤트의 `flags[3]`에도 오류 상태를 반영합니다.

### 보드 조작과 연결

현재 [top.v](can_do_encoder_test/can_do_encoder_test.srcs/sources_1/new/top.v)는 기존 포트 이름을 유지하고 READY·DIAG 입력과 A/B 출력을 추가했습니다. UART 명령 규격 확정 전까지 SW14 OFF에서 버튼이 배치 시작·중단 펄스를 대신 공급합니다. 이는 v1.5의 UART 시작을 구현한 것이 아니라 보드 연결 검증용 임시 조작입니다.

| 보드 입력 | 동작 |
| --- | --- |
| SW14 (`sw[2]`, T1) | OFF: 버튼 배치 시험, ON: 유휴 상태에서 로컬 파형 모드 |
| SW13·SW12 (`sw[1:0]`, U1·W2) | 실측 로컬 선택: 00 대기, 01 NORMAL, 10 NO_EDGE, 11 GAP_500 |
| BTNL (`btnU`, W19) | 배치 시작 요청 또는 선택한 로컬 파형 실행 |
| BTNR (`btnD`, T17) | 배치·로컬 실행 중단 |
| SW15 | active-high 로컬 reset |
| JB1·JB2 (A14·A16) | `test_ready`·`diag_fault` 입력 |
| JA1·JA2 (J1·L2) | `enc_a`·`enc_b` 출력 |

스위치·버튼은 2단 동기화 및 20 ms 안정 확인을 거칩니다. BTNR은 모드와 스위치 변화에 관계없이 독립적으로 확인하며, 중단 버튼이 눌린 동안에는 새 시작을 받지 않습니다. 모드 진입 시 이미 눌린 시작 버튼은 해제 후 다시 눌러야 합니다. 배치 시작 요청 후 새 READY 상승이 있어야 첫 회차가 시작됩니다. 이미 READY가 HIGH라면 재준비를 통해 LOW→HIGH를 만들어야 합니다. 각 회차 사이에도 STM32 STOP·필요 시 RESET·새 ARM_TEST가 필요합니다.

LED0=이벤트 FIFO 수락 가능, LED1=overflow, LED2=invalid, LED3=READY, LED4=DIAG, LED5=배치 활성, LED6=로컬 활성입니다. FND는 유휴 S, 대기 P, 파형 실행 r, 종료 d와 기존 E001/E002를 사용합니다. 로컬 모드는 STATUS에 유휴 상태를 보고합니다.

로컬 파형 확인은 [v1.5 관측 절차](../docs/FPGA_구현_스펙_v1.5.md)에 따라 모터 전원 차단·A/B 하네스 분리 후 수행합니다. READY·DIAG는 공통 GND의 3.3 V 로직 입력입니다.

### 통합 시뮬레이션

Vivado에서 프로젝트를 다시 연 뒤 **Run Simulation → Run Behavioral Simulation**을 실행하면 기본 simulation top인 `tb_top_integrated`가 다음 항목을 자동 판정합니다. 기존 독립 출력 시험용 `top_tb`는 원본 보존용이며 새 Top의 검증 대상으로 사용하지 않습니다.

- NORMAL → NO_EDGE → GAP_500, READY 재상승과 HOLD·복귀 경계의 A/B 전이
- DIAG 지연과 짧은 비계측 DIAG 상승, END 경계의 READY 하강 유예
- STATUS 주기·시험 이벤트 우선 송신, UART 프레임의 데이터·순번·CRC
- 첫 READY 전·회차 진행 중·END 직후·회차 사이 버튼 중단, 로컬 모드 진입·실행·종료

`tb_event_scheduler`는 동시 이벤트 순서·송신 정체·포화 상태 동시 읽기/쓰기·overflow·리셋을 별도로 검사합니다. 축소 시간 시뮬레이션은 실물 시간 교정과 보드 실측을 대신하지 않습니다.

Icarus Verilog에서는 저장소 루트에서 다음과 같이 새 통합 검사를 재현할 수 있습니다.

```powershell
New-Item -ItemType Directory -Force .local/fpga-top-integration | Out-Null
$sources = Get-ChildItem fpga/can_do_encoder_test/can_do_encoder_test.srcs/sources_1 -Recurse -File | Where-Object Extension -in '.v','.sv' | ForEach-Object FullName
iverilog -g2012 -s tb_top_integrated -o .local/fpga-top-integration/top.vvp $sources fpga/can_do_encoder_test/can_do_encoder_test.srcs/sim_1/new/tb_top_integrated.sv
Copy-Item fpga/can_do_encoder_test/can_do_encoder_test.srcs/sources_1/new/pwm_profile.mem .local/fpga-top-integration/
Push-Location .local/fpga-top-integration
try { vvp top.vvp } finally { Pop-Location }
```

Vivado 2021.2에서 Basys3 합성·배치·배선과 내부 100 MHz 타이밍을 확인했습니다(WNS 1.065 ns, WHS 0.078 ns, DRC 0건). 외부 입출력 지연 제약과 실물 파형은 별도 확인 대상입니다. 이전 독립 코어의 CRC 오류와 기존 단위 벤치의 초기화·검사 시점 문제는 그대로 보존했으므로 전체 `run_unit_tests.ps1` 통과를 뜻하지 않습니다. 새 통합 경로는 해당 코어를 사용하지 않습니다.
