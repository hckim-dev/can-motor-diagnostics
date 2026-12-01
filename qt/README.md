# PC Qt

운전·정지·고장 해제·시험 준비를 요청하고, 명령 결과와 모터 상태 및 시험 결과를 표시하는 Qt/C++ 앱 작업 영역입니다.

## 첫 빌드와 실행

1. Qt Creator에서 [`qt/CMakeLists.txt`](CMakeLists.txt)를 엽니다.
2. Qt 6.5 이상과 호환 컴파일러가 구성된 Desktop Kit를 선택하고 Debug로 빌드합니다. 프로젝트는 Qt Core와 Widgets를 사용합니다.
3. 실행해서 `CAN DO` 창이 표시되고 응답하는지, 창을 닫았을 때 정상 종료되는지 확인합니다. 확인한 PC와 Kit 이름, Qt 버전, 결과는 [개발 기록](HISTORY.md)에 남깁니다.

## 2단계 오프라인 화면

실행한 창의 오른쪽 위 목록에서 인계 v1.0의 13개 예제 상태를 바꿀 수 있습니다. 조작 버튼은 오프라인 요청 문구만 갱신합니다. 선택한 예제의 모터 값과 판정은 그대로 표시합니다.

자동 검증을 실행하려면 선택한 Kit의 CMake 빌드에 `CAN_DO_BUILD_QT_CHECKS=ON`을 지정합니다. Qt Test 모듈이 설치된 환경에서 전체 빌드 후 아래 명령을 실행합니다.

```powershell
ctest --test-dir <Qt 빌드 경로> --output-on-failure
```

검증은 13개 상태, 네 논리 창 크기와 두 배율을 사용하며, 각 배율의 Qt Test 로그는 빌드 폴더의 `offline_dashboard_*.log`에 기록됩니다.
