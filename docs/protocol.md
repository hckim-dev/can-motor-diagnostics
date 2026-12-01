# 통신 규격

기준은 CAN DO 시스템 설계서 **v1.5 부록 C0**입니다. C0가 바꾼 항목에는 C0를 적용하고, 세부 바이트 배치와 시험·로그 규칙은 아래 관련 절을 참조합니다.

| 링크 | 기본 구성 | 참고 절 |
| --- | --- | --- |
| Qt ↔ backend | TCP 5000, `can-do/1.1`, UTF-8 JSON 객체 1개에 LF 1개, LF 포함 최대 16,384바이트 | C0.2, C7 |
| backend ↔ 모터 STM32 | Classical CAN, 125 kbit/s, 표준 11-bit ID, 정의된 프레임 DLC 8, 다중 바이트 값 Little-endian, 프로젝트 CAN 규격 2.1 | C0.3, C2~C6 |
| FPGA → backend | 내장 USB-UART, 115200 8N1, 고정 22바이트 프레임, CRC-16/CCITT-FALSE | C0.4, C8~C10 |
| backend → FPGA | 내장 USB-UART 115200 8N1. 자동 시험 시작·중단 요청 설계 | 명령 형식·응답·재접속 정책은 협의 전 |

### Qt와 backend

서버는 연결 직후 `hello`(`stream_seq=0`), 현재 `snapshot` 순으로 보내고 이후 10Hz로 스냅샷을 보냅니다. `hello`에는 현재 `stream_id`와 `hello.data.protocol` 값 `"2.1"`이 들어갑니다. Qt는 현재 `stream_id`로 `control_heartbeat`와 `control_request`를 보냅니다. 요청은 `request_id`로 식별하며 서버는 `control_result`로 처리 결과를 반환합니다. Qt는 처리 결과와 실제 MCU 상태 스냅샷을 각각 표시합니다. 응답 유실 시 구동 명령을 자동 재시도하지 않습니다.

### backend와 모터 STM32

backend가 `OP_HELLO`(`0x701`), `OP_PERMIT`(`0x080`), `COMMAND`(`0x100`)를 전송합니다. 양측 HELLO 버전은 `2.1`이며 `2.0`에는 운전 허가를 부여하지 않습니다. `OP_PERMIT`의 b0은 제어 준비, b2는 출력 억제 요청이며 기본 구성의 b1·b3·b4는 0입니다. NC2는 `MOTOR_HELLO.capabilities` b4와 `MOTOR_STATE.status_flags` b7을 통해 보고합니다.

backend는 `COMMAND_RESULT`(`0x110`)의 `request_epoch`와 `cmd_seq`를 보낸 명령에 대조합니다. `MOTOR_STATE`(`0x200`)는 별도로 현재 상태를 갱신합니다. 공통 예제의 `ARM_TEST`는 opcode 4, 인자 0이며, 수락과 실행이 완료된 경우 결과와 상태에 `TEST_ARMED`가 나타납니다.

초기 제안값은 Qt heartbeat 100ms 주기·300ms 만료, CAN 허가 50ms 주기·모터 수신 기준 200ms 만료입니다. Qt 연결 종료를 감지하거나 heartbeat가 만료되면 backend는 신규 운전 요청을 차단하고 허가를 철회합니다. 재연결과 새 heartbeat는 운전 요청을 대신하지 않습니다.

### FPGA 시험

`TEST_READY`는 시험 시작 준비 상태를 나타냅니다. 시험 실행 판정은 별도로 CAN의 `TEST_ACTIVE`와 FPGA의 `BASELINE_START`부터 `END`까지의 증거를 연결합니다. 기본 시험은 `NORMAL`, `NO_EDGE`, `GAP_500`입니다. 시간 판정은 FPGA가 같은 시계에서 관측한 주입과 진단 응답을 사용합니다.

변경 요구사항은 backend의 UART 명령으로 자동 시험 배치를 시작하고 NORMAL → NO_EDGE → GAP_500을 순서대로 진행하는 것입니다. 각 시험은 별도 run_seq를 사용하며, backend가 회차 사이에 STM32 STOP·필요 시 RESET·ARM_TEST를 처리합니다. FPGA는 이전 회차 종료 뒤 READY LOW와 새 상승을 확인합니다. 기존 22바이트 이벤트는 FPGA 송신 규격이며, backend 송신 명령의 프레임·응답·중복 및 재연결 정책은 팀 협의 후 확정합니다.

### 통합 전에 확정할 항목

- STOP 이후 받은 `STOPPED` 또는 `FAULT`가 해당 억제 요청 처리 이후에 생성됐는지 확인하는 기준
- 실측형 FPGA 프로파일의 식별 정보를 시험 `run_id`에 연결하는 방법과 `GAP_500` 복귀 이후 발행된 CAN 근거를 구분하는 기준
- 비상정지 NC2 입력의 핀·전기 조건 및 실물 USB-CAN 송신·종단 확인

[공통 입력 예제](../tests/fixtures/)에서 위 기본 버전의 바이트와 메시지를 확인할 수 있습니다.
