# PC Qt

운전·정지·고장 해제·시험 준비를 요청하고, 명령 결과와 모터 상태 및 시험 결과를 표시하는 Qt/C++ 앱 작업 영역입니다.

## 첫 빌드와 실행

1. Qt Creator에서 [`qt/CMakeLists.txt`](CMakeLists.txt)를 엽니다.
2. Qt 6.5 이상과 호환 컴파일러가 구성된 Desktop Kit를 선택하고 Debug로 빌드합니다. 프로젝트는 Qt Core, Network, Widgets를 사용합니다.
3. 실행해서 `CAN DO` 창이 표시되고 응답하는지, 창을 닫았을 때 정상 종료되는지 확인합니다. 확인한 PC와 Kit 이름, Qt 버전, 결과는 [개발 기록](HISTORY.md)에 남깁니다.

## 코드 스타일

C++ 들여쓰기, 중괄호, 줄바꿈은 [Qt 영역의 clang-format 설정](.clang-format)을 따릅니다. 타입은 `PascalCase`, 함수와 변수는 `lowerCamelCase`를 사용합니다. 화면에 연결된 위젯의 `objectName`과 통신 필드 이름은 각각 UI와 프로토콜에서 정의한 이름을 따릅니다.

## 오프라인 화면

실행한 창의 오른쪽 위 목록에서 인계 v1.0의 13개 예제 상태를 바꿀 수 있습니다. 조작 버튼은 오프라인 요청 문구만 갱신합니다. 선택한 예제의 모터 값과 판정은 그대로 표시합니다.

자동 검증을 실행하려면 선택한 Kit의 CMake 빌드에 `CAN_DO_BUILD_QT_CHECKS=ON`을 지정합니다. Qt Test 모듈이 설치된 환경에서 전체 빌드 후 아래 명령을 실행합니다.

```powershell
ctest --test-dir <Qt 빌드 경로> --output-on-failure
```

검증은 13개 상태, 네 논리 창 크기와 두 배율을 사용하며, 각 배율의 Qt Test 로그는 빌드 폴더의 `offline_dashboard_*.log`에 기록됩니다.

## TCP 관측

인자 없이 실행하면 오프라인 예제 화면이 열립니다. Windows에서는 저장소를 연 WSL 터미널에서 기본 Backend 목업을 기동합니다.

```bash
python3 -m backend.tcp_mock --host 127.0.0.1 --port 5000
```

Windows의 Qt Creator에서 실행 인자로 `--host 127.0.0.1 --port 5000`을 설정하거나, 해당 Kit 실행 환경에서 아래처럼 실행합니다. 포트를 생략하면 5000을 사용합니다.

```powershell
.\qt.exe --host 127.0.0.1 --port 5000
```

관측 중에는 조작 버튼이 비활성화됩니다. `hello` 뒤 첫 `snapshot`을 받으면 상태를 표시합니다. TCP가 끊기면 현재값을 지우고 재접속한 스트림의 첫 스냅샷을 기다립니다. 소켓이 열린 채 500ms 동안 스냅샷이 없어도 현재 수치는 만료됩니다.

`CAN_DO_BUILD_QT_CHECKS=ON`으로 빌드한 `tcp_dashboard` 테스트는 로컬 TCP에서 분할·연속 수신, 16,384바이트 한계, 이벤트 중복, 만료와 재접속을 확인합니다. 통합 모의 진단·리플레이 실행은 [Backend 안내](../backend/README.md), 메시지 구조는 [TCP 규격](../docs/protocol.md)을 참고합니다.

## TCP 조작 목업

먼저 WSL의 저장소 루트에서 시험 준비 목업을 실행합니다.

```bash
python3 -m backend.tcp_mock --control --host 127.0.0.1 --port 5000
```

Qt Creator 실행 인자에 `--host 127.0.0.1 --profile arm-mock`을 지정합니다. 시험 준비 버튼을 누른 뒤 명령의 처리 완료와 MCU 상태의 `TEST_ARMED`를 각각 확인합니다.

| Qt 프로필 | 대응 Backend | 가능한 명령 |
| --- | --- | --- |
| `observe` | 기본값, 관측 서버와 리플레이 | 관측 |
| `arm-mock` | `backend.tcp_mock --control` | 시험 준비 |
| `virtual-can` | `backend.tcp_can_mock` | TEST 모드의 시험 준비, REAL 모드의 운전 시작, 정지·고장 해제 |
| `power-off-test` | 실제 장치의 전원 차단 시험 프로필 | TEST 모드의 시험 준비·고장 해제와 정지 |

조작 프로필은 대응하는 Backend에 연결할 때 지정합니다. 읽기 전용이나 리플레이를 알리는 서버에서는 heartbeat와 명령 송신이 차단됩니다. 현재 스트림의 첫 스냅샷부터 100ms 간격으로 heartbeat를 보내며, 스냅샷이 만료되면 중단합니다. 명령에는 개별 `request_id`를 부여합니다. Qt가 2초 안에 최종 응답을 받지 못하면 결과 미확인으로 표시하고, 재접속 후에는 새 클릭을 기다립니다. 실물 조작은 아래 전원 차단 TEST 절차를 따릅니다. 전체 실물 연동과 응답시간 계측은 확인 대기입니다.

## Jetson에서 실행한 조작 목업에 연결

Jetson에서 `backend.tcp_mock --control`을 시험망 주소의 5000번 포트에 열었다면, Windows Qt Creator의 실행 인자에 `--host <Jetson IP> --port 5000 --profile arm-mock`을 지정합니다.

시험 준비 버튼을 누르면 `ARM_TEST` 처리 완료와 목업 MCU의 `TEST_ARMED` 상태가 각각 표시됩니다. 화면에서 `목업` 표기를 확인합니다. 상태만 보려면 `--profile observe`를 사용합니다.

## 실물 전원 차단 TEST 연결

Jetson의 조작 서버는 `127.0.0.1:5000`에서 연결을 받습니다. 별도 PC에서는 SSH 터널을 열고 Qt에서 `--host 127.0.0.1 --port 15000 --profile power-off-test`로 연결합니다. `user@jetson`은 실제 Jetson 로그인 주소로 바꿉니다.

```sh
ssh -N -L 15000:127.0.0.1:5000 user@jetson
```

[백엔드 실행 조건](../backend/README.md#전원-차단-조작과-진단-기록-통합)과 [시험 준비 절차](../docs/integration.md)를 확인하세요. 모의 시험 영상과 Windows의 Basys3 직결 시연은 [프로젝트 산출물](../docs/presentation/README.md)에 있습니다.

## FPGA 배치 시험 확인

현재 보드의 수동 배치에서는 Basys3의 `SW14`를 OFF에 두고 `BTNL`로 새 배치를 요청한 뒤, Qt에서 **시험 준비**를 눌러 새 READY 상승을 만듭니다. 이미 READY가 HIGH라면 정지 후 다시 시험 준비를 요청합니다. 배치가 진행 중이면 회차 사이에 Qt에서 정지, 필요 시 고장 해제, 새 시험 준비를 순서대로 진행합니다. Basys3의 배치 중단 입력은 `BTNR`입니다. [FPGA 보드 조작과 연결](../fpga/README.md#보드-조작과-연결)

Jetson 통합 모니터의 `source=live`에서 FPGA 입력·MCU 응답·Jetson 판정·Windows Qt 표시를 같은 회차로 대조합니다. Qt는 서버가 보고한 시나리오를 `NORMAL`, `NO_EDGE`, `GAP_500`로 표시합니다. [Backend 실물 확인 절차](../backend/README.md#jetson-실물-연결-확인)
