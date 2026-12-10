# 발표용 NO_EDGE Qt 화면 촬영

[발표에 사용한 21초 시연 영상](../../docs/presentation/can-do-no-edge-qt-simulation.mp4)을 저장소에서 볼 수 있습니다. 아래 절차는 Qt 목업을 촬영하거나 자동 편집본을 재생성하는 방법입니다.

## Windows Qt 화면을 직접 녹화하기

WSL의 저장소 루트에서 촬영용 backend를 실행합니다.

```bash
python3 -m backend.tcp_no_edge_demo
```

Windows에서 빌드한 `qt.exe`로 접속합니다. Qt Creator의 실행 인수에 같은 옵션을 넣어도 됩니다.

```powershell
.\qt.exe --host 127.0.0.1 --port 15001 --profile virtual-can
```

1. 창을 키워 최근 이벤트가 보이게 하고, 상단의 **시뮬레이션**과 **TCP 연결**을 확인합니다.
2. 화면 녹화를 시작하고 **시험 준비**를 한 번 누릅니다.
3. 준비 약 2초, 정상 A/B 전이 약 3초, NO_EDGE 주입 뒤 A/B 유지 약 3초가 이어집니다.
4. `FEEDBACK_MISSING`과 **PASS 통과**가 보이면 2초 정도 유지하고 녹화를 끝냅니다. PASS는 모의 시험에서 예상한 고장을 확인했다는 뜻입니다.
5. 재촬영할 때는 완료 화면에서 **고장 해제**를 누릅니다. 시험 도중에는 **정지**를 눌러 중단할 수 있습니다. `STOPPED`와 **시험 대기**가 보이면 다음 회차를 시작합니다.

## 자동 캡처와 영상 편집

Windows의 Qt 6 Desktop Kit, CMake, Ninja, FFmpeg와 Python Pillow를 사용합니다. 위의 촬영용 backend를 실행한 상태에서 진행합니다.

Windows에서 [FPGA 파형](../../fpga/README.md#발표용-no_edge-파형-생성)을 먼저 생성합니다. 저장소 루트에서 아래 명령을 실행합니다. Qt 도구는 설치한 Kit의 경로에 맞춥니다.

```powershell
$kit = 'C:/msys64/ucrt64'
$env:Path = "$kit/bin;$env:Path"
cmake -S qt/no-edge-video -B .local/no-edge-video/qt-build -G Ninja -DCMAKE_PREFIX_PATH="$kit"
cmake --build .local/no-edge-video/qt-build
$env:QT_QPA_PLATFORM = 'windows'
.\.local\no-edge-video\qt-build\qt_demo_capture.exe .local/no-edge-video/edit/qt-motion
py -3 qt/no-edge-video/build_preview.py
```

`.local/no-edge-video/edit/can-do-no-edge-reviewed.mp4`에 28초 영상이 생성됩니다. 캡처 도구는 Qt에서 시험 준비 버튼을 클릭하고 `TEST_ARMED`, `TEST_ACTIVE`, `FAULT`와 `PASS`를 확인합니다. 영상은 Qt 목업과 FPGA RTL 시뮬레이션을 표시하며, 실물 전경과 스위치 촬영본은 별도로 추가할 수 있습니다.
