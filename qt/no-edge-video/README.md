# 발표용 NO_EDGE 영상 만들기

Windows의 Qt 6 Desktop Kit, CMake, Ninja, FFmpeg와 Python Pillow를 사용합니다. WSL에서 촬영용 backend를 실행합니다.

```bash
python3 -m backend.tcp_no_edge_demo
```

Windows에서 [FPGA 파형](../../fpga/README.md#발표용-no_edge-파형-생성)을 먼저 생성합니다. 저장소 루트에서 아래 명령을 실행합니다. Qt 도구는 설치한 Kit의 경로에 맞춥니다.

```powershell
$kit = 'C:/msys64/ucrt64'
$env:Path = "$kit/bin;$env:Path"
cmake -S qt/no-edge-video -B .local/no-edge-video/qt-build -G Ninja -DCMAKE_PREFIX_PATH="$kit"
cmake --build .local/no-edge-video/qt-build
$env:QT_QPA_PLATFORM = 'offscreen'
.\.local\no-edge-video\qt-build\qt_demo_capture.exe .local/no-edge-video/edit/qt-motion
py -3 qt/no-edge-video/build_preview.py
```

`.local/no-edge-video/edit/can-do-no-edge-reviewed.mp4`에 28초 영상이 생성됩니다. 캡처 도구는 Qt에서 시험 준비 버튼을 클릭하고 `TEST_ARMED`, `TEST_ACTIVE`, `FAULT`와 `PASS`를 확인합니다. 영상은 Qt 목업과 FPGA RTL 시뮬레이션을 표시하며, 실물 전경과 스위치 촬영본은 별도로 추가할 수 있습니다.
