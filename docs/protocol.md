# 통신 규격

통합 시스템의 기준은 [CAN DO 시스템 설계서 **v1.5 부록 C0**](CAN_DO_System_Design_v1.5.docx)입니다. C0가 바꾼 항목에는 C0를 적용하고, 세부 바이트 배치와 시험·로그 규칙은 아래 관련 절을 참조합니다. Basys3–Windows 직결 구성의 통신과 실행 방법은 [직결 시연 안내](https://github.com/hckim-dev/can-motor-diagnostics/blob/demo/real-test-switch/fpga/real-test-demo/README.md)에 있습니다.

| 링크 | 기본 구성 | 참고 절 |
| --- | --- | --- |
| Qt ↔ backend | TCP 5000, `can-do/1.1`, UTF-8 JSON 객체 1개에 LF 1개, LF 포함 최대 16,384바이트 | C0.2, C7 |
| backend ↔ 모터 STM32 | Classical CAN, 125 kbit/s, 표준 11-bit ID, 정의된 프레임 DLC 8, 다중 바이트 값 Little-endian, 프로젝트 CAN 규격 2.1 | C0.3, C2~C6 |
| FPGA → backend | 내장 USB-UART, 115200 8N1, 고정 22바이트 프레임, CRC-16/CCITT-FALSE | C0.4, C8~C10 |
| backend → FPGA | 내장 USB-UART 115200 8N1. 자동 시험 시작·중단 요청 설계 | 명령 형식·응답·재접속 정책은 협의 전 |

### Qt와 backend

서버는 연결 직후 `hello`(`stream_seq=0`), 현재 `snapshot` 순으로 보내고 이후 10Hz로 스냅샷을 보냅니다. `hello`에는 현재 `stream_id`와 `hello.data.protocol` 값 `"2.1"`이 들어갑니다. Qt는 현재 `stream_id`로 `control_heartbeat`와 `control_request`를 보냅니다. 요청은 `request_id`로 식별하며 서버는 `control_result`로 처리 결과를 반환합니다. Qt는 처리 결과와 실제 MCU 상태 스냅샷을 각각 표시합니다. 응답 유실 시 구동 명령을 자동 재시도하지 않습니다.

통합 모니터는 첫 스냅샷 뒤 CAN·FPGA·기록의 `service` 메시지를 보내며, 이후 변경된 항목을 보냅니다. `data`에는 `name`, `status`, `reason`(없으면 `null`), `retries`, `dropped`가 들어갑니다. `retries`는 마지막으로 기록된 재시도 차수이고 `dropped`는 확인된 누적 손실입니다.

STOP 요청 후 backend가 같은 MCU 부팅의 새 epoch에서 `STOPPED` 또는 `FAULT`를 확인하면 현재 연결에 `stop_confirmation`을 보냅니다. `data`에는 해당 STOP의 `request_id`, 관측한 `motor_epoch`, `stop_state`가 들어갑니다. 근거는 유효한 억제 제출 기준 이후 수신한 상태이며 확인 시간은 요청부터 2초입니다. Qt는 이 메시지와 기존 `control_result`를 도착 순서에 관계없이 함께 표시합니다.

`event.data`에는 `event_id`, `category`, `code`, `severity`, `context`가 들어갑니다. 시험 판정은 `category=test`로 구분합니다. MCU가 보고한 고장 마스크 변경은 `fault/MOTOR_FAULT_CHANGED`로, 장치 단절·재연결·재시도와 CAN 수신 큐 손실은 `link`로 전달합니다. 원본에서 파생된 이벤트는 `context.record_id`를 포함합니다. 송신 시점에 관측한 motor·operator 링크 변화는 `link/LINK_CHANGED`로 보내며, 상태 만료를 고장 해제로 표시하지 않습니다.

첫 스냅샷에 완료된 시험이 있으면 통합 모니터는 해당 회차의 판정 이벤트를 원래 `event_id`로 한 번 전달합니다. Qt는 최근 이벤트 100건과 표시 중인 판정의 ID로 중복을 걸러냅니다. 따라서 재접속해도 같은 판정이 이력에 다시 쌓이지 않습니다.

TCP 리플레이의 `source`는 `replay`이며 `hello.data.replay_of`는 읽고 있는 기록의 `backend_session`입니다. 제어 요청에는 `READ_ONLY`를 반환합니다. 시험 이벤트는 원본과 비교한 뒤 원본 `event_id`를 유지해 보냅니다.

### backend와 모터 STM32

backend가 `OP_HELLO`(`0x701`), `OP_PERMIT`(`0x080`), `COMMAND`(`0x100`)를 전송합니다. 양측 HELLO 버전은 `2.1`이며 `2.0`에는 운전 허가를 부여하지 않습니다. `OP_PERMIT`의 b0은 제어 준비, b2는 출력 억제 요청이며 기본 구성의 b1·b3·b4는 0입니다. NC2는 `MOTOR_HELLO.capabilities` b4와 `MOTOR_STATE.status_flags` b7을 통해 보고합니다.

backend는 `COMMAND_RESULT`(`0x110`)의 `request_epoch`와 `cmd_seq`를 보낸 명령에 대조합니다. `MOTOR_STATE`(`0x200`)는 별도로 현재 상태를 갱신합니다. 공통 예제의 `ARM_TEST`는 opcode 4, 인자 0이며, 수락과 실행이 완료된 경우 결과와 상태에 `TEST_ARMED`가 나타납니다.

초기 제안값은 Qt heartbeat 100ms 주기·300ms 만료, CAN 허가 50ms 주기·모터 수신 기준 200ms 만료입니다. Qt 연결 종료를 감지하거나 heartbeat가 만료되면 backend는 신규 운전 요청을 차단하고 허가를 철회합니다. 재연결과 새 heartbeat는 운전 요청을 대신하지 않습니다.

### FPGA 시험

`TEST_READY`는 시험 시작 준비 상태를 나타냅니다. 시험 실행 판정은 별도로 CAN의 `TEST_ACTIVE`와 FPGA의 `BASELINE_START`부터 `END`까지의 증거를 연결합니다. 기본 시험은 `NORMAL`, `NO_EDGE`, `GAP_500`입니다. 시간 판정은 FPGA가 같은 시계에서 관측한 주입과 진단 응답을 사용합니다.

현재 Basys3는 보드 버튼으로 NORMAL → NO_EDGE → GAP_500 배치를 시작·중단하고 기존 22바이트 UART 이벤트를 송신합니다. 각 시험은 별도 `run_seq`를 사용하며, FPGA는 회차 종료 뒤 READY LOW와 새 상승을 확인합니다. [보드 조작과 검증](../fpga/README.md#보드-조작과-연결)

향후 자동 배치에서는 backend가 UART로 시작·중단을 요청하고, 회차 사이에 STM32 STOP·필요 시 RESET·ARM_TEST를 처리합니다. 명령 프레임·응답·중복 처리와 재연결 정책은 팀 협의 후 확정합니다.

### 통합 전에 확정할 항목

- 실물 CAN에서 STOP의 억제 제출, 새 epoch의 `STOPPED` 또는 `FAULT`, 실제 축 정지 시점 비교
- 실측형 FPGA 프로파일의 식별 정보를 시험 `run_id`에 연결하는 방법과 `GAP_500` 복귀 이후 발행된 CAN 근거를 구분하는 기준
- 비상정지 NC2 입력의 핀·전기 조건 및 실물 USB-CAN 송신·종단 확인

[공통 입력 예제](../tests/fixtures/)에서 위 기본 버전의 바이트와 메시지를 확인할 수 있습니다.
