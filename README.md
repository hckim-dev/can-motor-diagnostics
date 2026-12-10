# CAN DO

CAN DO는 6V 모터 제어기의 엔코더 신호 유실 감지와 고장 보고를 검증하는 팀 프로젝트입니다. Basys3가 시험 A/B를 만들고, STM32가 관측한 고장을 CAN으로 보고하면 Jetson이 시험 결과를 판정하고 Qt에 표시하도록 설계했습니다.

## 발표자료와 시연

- [발표자료 PDF · 24장](docs/presentation/can-do-presentation.pdf)에서 설계, 파트별 구현과 검증 결과를 볼 수 있습니다.
- [NO_EDGE 시연 영상 · 21초](docs/presentation/can-do-no-edge-qt-simulation.mp4)는 실물 장비 전경과 Qt 모의 시험을 담고 있습니다. 화면의 `PASS`는 모의 입력에서 예상한 고장 판정이 표시됐다는 뜻입니다. [GitHub 첨부 링크](https://github.com/user-attachments/assets/33e8a880-d946-4dd6-8618-639dbf7e07fb)
- [Basys3 직결 실물 시연](https://github.com/hckim-dev/can-motor-diagnostics/blob/demo/real-test-switch/fpga/real-test-demo/README.md)에서는 Windows Qt에서 실제 모터의 엔코더 A/B와 FPGA의 NO_EDGE 시험 파형을 확인했습니다. 녹화본과 실행 절차의 검증 범위는 [문서 안내](docs/README.md)에서 확인할 수 있습니다.

## 통합 시스템 구조

```text
PC Qt ↔ TCP ↔ Jetson backend ↔ CAN ↔ 모터 STM32
Basys3 → USB-UART → Jetson backend
실제 모터 엔코더 A/B ─┐
Basys3 시험 A/B ──────┴→ MUX → 모터 STM32
모터 STM32 → TEST_READY / DIAG_FAULT → Basys3
```

[장비 전경과 장치별 역할](docs/architecture.md)에서 조립한 장비 배치를 볼 수 있습니다.

## 확인한 범위

| 환경 | 확인한 동작 |
| --- | --- |
| FPGA RTL 시뮬레이션 | 정상·지속 유실·일시 단절 A/B와 UART 이벤트 |
| STM32 호스트 통합 시험 | FPGA RTL에서 만든 카운트 입력으로 전원 차단 TEST 상태, DIAG와 CAN 고장 보고 확인 |
| Jetson 합성 입력·Qt 목업 | 같은 회차의 CAN·UART 증거 판정, Qt 시험 준비와 상태·결과 표시 |
| 실물 Basys3 | 단독 UART 송신과 별도 직결 시연의 모터 회전·엔코더 A/B 표시 |

STM32·Jetson·FPGA의 실물 전체 연동과 응답시간 계측은 확인 대기입니다. [통합 단계와 합격 기준](docs/integration.md)을 참고하세요.

## 장비 없이 확인

Linux 또는 WSL의 저장소 루트에서 Python 3.10 이상으로 Backend 회귀 테스트를 실행할 수 있습니다.

```bash
python3 -X dev -W error -m unittest discover -s tests -p 'check_*.py'
```

## 작업 영역

| 경로 | 담당 영역 |
| --- | --- |
| [qt/](qt/) | PC Qt/C++ 조작 화면, 상태와 요청 결과 표시 · [개발 기록](qt/HISTORY.md) |
| [backend/](backend/) | Jetson Orin Nano에서 실행하는 Python 제어·진단 서비스 · [개발 기록](backend/HISTORY.md) |
| [firmware/motor-stm32/](firmware/motor-stm32/) | NUCLEO-F103RB 모터 제어·보호·CAN 보고 · [개발 기록](firmware/motor-stm32/HISTORY.md) |
| [fpga/](fpga/) | Basys3 시험 파형, GPIO 응답 시간 측정, UART 전송 · [개발 기록](fpga/HISTORY.md) |
| [tests/fixtures/](tests/fixtures/) | 부품 간 송수신을 검증하는 공통 입력 예제 |

[문서 안내](docs/README.md)에서 구조·통신·결선·시험 자료를 찾을 수 있습니다. 세부 프레임과 정합성은 [시스템 설계서 v1.5](docs/CAN_DO_System_Design_v1.5.docx)의 부록 C0와 [통신 규격](docs/protocol.md)을 참고하세요. 개발과 통합은 [단계별 합격 기준](docs/integration.md)을 따릅니다. 프레임이나 상태 전이를 바꾸는 PR에서는 관련 문서와 예제를 함께 갱신하고, 송신·수신 담당자가 함께 검토합니다.

도구 버전과 빌드·실행 방법은 각 작업 영역의 README에 있습니다. 보드 조립 시 [만능기판 배선 가이드](docs/perfboard-wiring.md)를 참고하세요.

기능 완료, 원인 규명, 설계 결정, 주요 검증은 [공통 양식](docs/development-history.md)으로 각 작업 영역의 개발 기록에 남깁니다.
