# 모터 STM32

NUCLEO-F103RB의 PWM·엔코더·전원 계측, 모드·고장 상태, CAN 명령 처리와 FPGA 관측 GPIO를 구현하는 작업 영역입니다.

첫 작업은 모터 전원을 차단한 상태에서 CAN 입력으로 부팅 출력, 허가 소실, 현재 세션과 정지 우선 동작을 확인하는 것입니다. [통신 규격](../../docs/protocol.md)을 참조합니다.

프로젝트를 추가할 때 도구 버전과 빌드·다운로드 방법을 이 문서에 기록합니다. 빌드에 필요한 프로젝트 설정·소스·링커 파일을 함께 추적합니다.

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

현재 펌웨어는 상태에 REAL을 보고하고 ARM_TEST를 거부합니다. 모드 입력, READY·DIAG 출력, TEST 상태 전이 구현과 실물 검증이 남아 있습니다. [변경 전 통합시험 결과](HISTORY.md)를 참조하세요.
