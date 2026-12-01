# PC Qt

운전·정지·고장 해제·시험 준비를 요청하고, 명령 결과와 모터 상태 및 시험 결과를 표시하는 Qt/C++ 앱 작업 영역입니다.

## 첫 빌드와 실행

1. Qt Creator에서 [`qt/CMakeLists.txt`](CMakeLists.txt)를 엽니다.
2. Qt 6.5 이상과 호환 컴파일러가 구성된 Desktop Kit를 선택하고 Debug로 빌드합니다. 프로젝트는 Qt Core, Network, Widgets를 사용합니다.
3. 실행해서 `CAN DO` 창이 표시되고 응답하는지, 창을 닫았을 때 정상 종료되는지 확인합니다. 확인한 PC와 Kit 이름, Qt 버전, 결과는 [개발 기록](HISTORY.md)에 남깁니다.

## 2단계 오프라인 화면

실행한 창의 오른쪽 위 목록에서 인계 v1.0의 13개 예제 상태를 바꿀 수 있습니다. 조작 버튼은 오프라인 요청 문구만 갱신합니다. 선택한 예제의 모터 값과 판정은 그대로 표시합니다.

자동 검증을 실행하려면 선택한 Kit의 CMake 빌드에 `CAN_DO_BUILD_QT_CHECKS=ON`을 지정합니다. Qt Test 모듈이 설치된 환경에서 전체 빌드 후 아래 명령을 실행합니다.

```powershell
ctest --test-dir <Qt 빌드 경로> --output-on-failure
```

검증은 13개 상태, 네 논리 창 크기와 두 배율을 사용하며, 각 배율의 Qt Test 로그는 빌드 폴더의 `offline_dashboard_*.log`에 기록됩니다.

## 3단계 TCP 관측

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
