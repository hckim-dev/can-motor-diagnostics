# CAN DO

CAN DO는 6V 모터 제어기의 엔코더 신호 유실 감지와 고장 보고를 검증하는 팀 프로젝트입니다. Basys3가 시험 A/B를 만들고, STM32가 관측한 고장을 CAN으로 보고하면 Jetson이 시험 결과를 판정하고 Qt에 표시하도록 설계했습니다.

## 시작하기

- **화면 실행** · [Qt 빌드와 실행](qt/README.md#첫-빌드와-실행) 후 인자 없이 열면 오프라인 예제를 볼 수 있습니다. 시험 준비 요청까지 확인하려면 [TCP 조작 목업](qt/README.md#tcp-조작-목업)을 실행하세요.
- **장비 연결과 시험** · [만능기판 배선 가이드](docs/perfboard-wiring.md)와 [통합 단계별 합격 기준](docs/integration.md)을 참고하세요.

백엔드 회귀 테스트는 Linux 또는 WSL의 저장소 루트에서 Python 3.10 이상으로 실행합니다.

```bash
python3 -X dev -W error -m unittest discover -s tests -p 'check_*.py'
```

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

## 구성 요소

| 구성 요소 | 역할 | 개발 기록 |
| --- | --- | --- |
| [Qt](qt/README.md) | C++ 조작 화면, 상태와 요청 결과 표시 | [Qt 기록](qt/HISTORY.md) |
| [Jetson 백엔드](backend/README.md) | Python 제어·진단 서비스, CAN·UART 수집과 판정 | [백엔드 기록](backend/HISTORY.md) |
| [STM32 펌웨어](firmware/motor-stm32/README.md) | 모터 제어·보호와 CAN 보고 | [펌웨어 기록](firmware/motor-stm32/HISTORY.md) |
| [Basys3 FPGA](fpga/README.md) | 시험 파형, GPIO 응답시간 측정, UART 전송 | [FPGA 기록](fpga/HISTORY.md) |

[기술 문서](docs/README.md) · [공통 시험 입력](tests/fixtures/README.md) · [프로젝트 산출물](docs/presentation/README.md)
