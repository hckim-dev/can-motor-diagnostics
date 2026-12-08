# CAN DO

CAN DO는 6V 모터 제어보드가 엔코더 피드백 유실을 감지하고 보고하는지 검증하는 팀 프로젝트입니다. Qt에서 운전과 시험 준비를 요청하고, FPGA에서 재현한 시험 신호에 대한 STM32의 응답을 Jetson에서 판정하도록 설계했습니다.

```text
PC Qt ↔ TCP ↔ Jetson backend ↔ CAN ↔ 모터 STM32
Basys3 → USB-UART → Jetson backend
Basys3 → 시험 A/B → MUX → 모터 STM32
모터 STM32 → TEST_READY / DIAG_FAULT → Basys3
```

## 장비 없이 확인

FPGA의 시험 파형과 UART 이벤트는 RTL 시뮬레이션에서 확인했습니다. FPGA A/B 전이를 입력으로 사용한 호스트 시험에서 STM32 펌웨어의 전원 차단 TEST와 Qt 조작 연동을 검증했습니다. Jetson backend의 시험 판정은 합성 CAN·UART 입력으로 검증했습니다.

실물에서는 Basys3의 단독 UART 송신을 확인했습니다. Jetson·STM32·FPGA의 전체 연동, 엔코더 A/B 도달 여부와 GPIO 응답시간 계측은 확인 대기입니다. [통합 단계와 합격 기준](docs/integration.md)을 참고하세요.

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

먼저 [시스템 구조](docs/architecture.md)와 [통신 규격](docs/protocol.md)을 확인하고, [시스템 설계서 v1.5](docs/CAN_DO_System_Design_v1.5.docx)의 상세 표를 함께 참고하세요. 개발과 통합은 [단계별 합격 기준](docs/integration.md)을 따릅니다. 프레임이나 상태 전이를 바꾸는 PR에서는 관련 문서와 예제를 함께 갱신하고, 송신·수신 담당자가 함께 검토합니다.

도구 버전과 빌드·실행 방법은 각 작업 영역의 README에 있습니다. 보드 조립 시 [만능기판 배선 가이드](docs/perfboard-wiring.md)를 참고하세요.

기능 완료, 원인 규명, 설계 결정, 주요 검증은 [공통 양식](docs/development-history.md)으로 각 작업 영역의 개발 기록에 남깁니다.
