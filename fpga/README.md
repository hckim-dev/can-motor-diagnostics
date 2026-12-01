# FPGA

Basys3의 A/B 시험 파형, `TEST_READY`·`DIAG_FAULT` 관측, USB-UART 이벤트 전송을 구현하는 작업 영역입니다.

`can_do_encoder_test.srcs/sources_1/new/fpga_test_core.v`는 UART 명령 수신 프로토콜과 분리된 시험 실행 코어 초안입니다. NORMAL → NO_EDGE → GAP_500 상태 흐름, A/B 출력, DIAG 상승 시각 측정, 22바이트 UART 이벤트 전송을 포함합니다. `batch_start`·`batch_stop`은 추후 확정되는 UART 파서가 연결할 펄스 인터페이스입니다. 현재 저장된 Vivado `top.v`/XPR에는 아직 연결되지 않았으므로 보드 bitstream 완료를 뜻하지 않습니다.

축소 시간 시뮬레이션은 `can_do_encoder_test.srcs/sim_1/new/tb_fpga_test_core.v`에서 수행하도록 추가했습니다. Vivado 2020.2의 `xvlog`/`xelab` 정적 컴파일은 확인했으며, 현재 실행 환경에서 XSim 실행 파일 생성이 실패해 파형 동작 결과는 미확인입니다.

첫 작업은 RTL 테스트벤치에서 NORMAL, NO_EDGE, GAP_500의 파형, 이벤트 순서, 시간값과 CRC를 확인하는 것입니다. [FPGA 통신 규격](../docs/protocol.md)과 [UART 예제](../tests/fixtures/fpga-uart-1.0.hex)를 참조합니다.


## 설계 문서

- [FPGA 구현 스펙 v1.4](../docs/FPGA_구현_스펙_v1.4.md) · [PDF](../docs/FPGA_구현_스펙_v1.4.pdf)
- [FPGA 구현 스펙 v1.3](../docs/FPGA_구현_스펙_v1.3.md)
- [FPGA 모듈 구조 및 포트](FPGA_모듈구조.md)
- [FPGA 모듈 연결도](FPGA_모듈_연결도.svg)
- [시스템 설계 v1.5](../CAN_DO_System_Design_v1.5.docx)
- [시험 지그 완성 예상도와 구매 목록](../docs/assets/motor-test-jig-overview-v2.png)

## 인수인계

- 자동 시험은 Jetson의 UART 명령으로 시작하며 NORMAL → NO_EDGE → GAP_500 순서다. 시나리오 사이에는 이전 회차 마감 확인, STM32 STOP, 필요 시 RESET, 새 ARM_TEST와 TEST_READY 상승이 필요하다. UART 명령 프레임과 중단·재시작·중복 처리 규격은 미확정이다. 구현 스펙 v1.4의 수동 시작·선택 부분은 변경 전 설계다. 최신 포트·흐름은 모듈 구조와 연결도를 따른다.
- [Vivado 프로젝트](can_do_encoder_test/can_do_encoder_test.xpr)는 작업 초안이다. 현재 설정은 Versal 부품과 작업 PC의 외부 XDC를 참조한다. Basys3 목표 부품은 `xc7a35tcpg236-1`이다. 현재 Top의 신호 방향과 하위 모듈 포트를 설계에 맞춰야 하며, 하위 RTL 파일 9개는 빈 자리표시자다. 합성과 보드 시험은 미실행이다.
- 지그 구매처는 디바이스마트와 쿠팡으로 제한한다. 지그 이미지 기준 배송비 포함 기본 예산은 44,980원이며, 멀티미터를 추가하면 49,380원이다. 실제 조립과 출고 일정은 확인 전이다.

## FND와 이벤트 USB-UART 통합

[Vivado 프로젝트](can_do_encoder_test/can_do_encoder_test.xpr)의 `top`이 기존 `fnd_controller`, 이벤트 FIFO, 22바이트 프레임 조립기와 UART 송신기를 직접 연결합니다.

```text
top
  ├─ event_uart_pipeline → event_fifo → frame_encoder → uart_tx
  └─ fnd_controller
```

이벤트는 `event_valid && event_ready`인 클록에 저장됩니다. 현재 독립 시험 Top은 BTNU 상승 에지에서 고정 시험 이벤트를 생성합니다.

FND 상태는 `0=S`, `1=P`, `2=r`, `3=d`입니다. FIFO overflow는 `E001`, 상위 시험 제어기의 `invalid`는 `E002`로 표시합니다. 두 오류가 동시에 있으면 `E001`이 우선이며, 이후 수락되는 UART 이벤트의 `flags[3]`에도 오류 상태를 반영합니다.

현재 `scenario_ctrl`, `event_scheduler` 등 자리표시자 모듈에는 동작 RTL이 없습니다. 완성 후 `top`의 고정 이벤트 필드를 해당 출력으로 교체해야 합니다.

### 담당 기능 독립 시험 Top

현재 [top.v](can_do_encoder_test/can_do_encoder_test.srcs/sources_1/new/top.v)는 다른 담당자의 A/B 생성·시험 제어·응답 계측 없이 FND와 이벤트 UART 경로만 확인하는 보드용 Top입니다.

| 보드 입력 | 동작 |
| --- | --- |
| SW0~SW2 | `0=S`, `1=P`, `2=r`, `3=d`, `4=E001`, `5=E002` 표시 선택 |
| BTNU | 첫 누름에서 공통 INJECT 골든 벡터와 같은 이벤트를 FIFO에 저장하고 UART 송신 |
| BTND | 누르는 동안 invalid를 활성화해 `E002`와 UART `flags[3]` 확인 |
| SW15 | active-high 로컬 reset |

LED0은 FIFO가 새 이벤트를 받을 수 있는 상태, LED1은 래치된 overflow, LED2는 동기화된 invalid 상태입니다. BTNU에는 동기화와 상승 에지 검출만 적용했으므로 실제 버튼 바운스로 프레임이 여러 건 들어올 수 있습니다.

다른 담당 모듈이 완성되면 `top.v`의 고정 이벤트 필드를 `event_scheduler` 출력으로 교체합니다. FIFO·프레임·UART·FND 인스턴스는 그대로 사용합니다.

### 통합 시뮬레이션

Vivado에서 프로젝트를 연 뒤 **Run Simulation → Run Behavioral Simulation**을 실행하면 기본 simulation top인 `top_tb`가 다음 항목을 자동 판정합니다.

- SW 상태별 `S / P / r / d` 표시
- BTND 입력의 `E002` 표시
- BTNU 한 번에 대한 22바이트 UART 골든 프레임
- 빠른 연속 입력의 FIFO overflow 래치와 `E001` 우선 표시

성공하면 Tcl Console에 `PASS: top FND states, E002, 22-byte UART frame, FIFO overflow/E001`가 출력됩니다.
