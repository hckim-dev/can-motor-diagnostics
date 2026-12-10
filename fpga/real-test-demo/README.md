# Basys3 REAL/TEST 직결 시연

Basys3가 스위치와 엔코더 A/B를 읽고, USB-UART로 Windows PC에 전달한다. Windows 중계기와 Qt는 파형과 FPGA 상태를 읽기 전용으로 표시한다.

## 연결

| 기능 | Basys3 | 연결 |
| --- | --- | --- |
| 모드 입력 | JC1 (K17) | 스위치의 한 극에서 공통(C1 또는 C2)을 JC1에, 그 공통과 REAL 위치에서 도통되는 접점을 JC5(GND)에 연결. 10 kΩ은 JC1과 JC6(3.3 V) 사이 |
| 실제 엔코더 A | JC2 (M18) | FIT0482 엔코더 A |
| 실제 엔코더 B | JC3 (N17) | FIT0482 엔코더 B |
| 엔코더 전원 | JC6, JC5 | FIT0482 엔코더 전원 3.3 V와 GND |
| 모터 구동 | JA3 (J2) | MDD3A **제어 헤더** M1A. 10 kΩ은 제어 M1A와 공통 GND 사이 |
| 모터 드라이버 기준 | JA5 또는 JC5 | MDD3A **제어 헤더** GND와 M1B |
| PC | USB J4 | Windows USB. Basys3 전원 점퍼는 USB 위치 |

FIT0482의 모터 전원선 두 가닥은 MDD3A **나사 출력 단자** M1A·M1B에 연결한다. MDD3A 전력 입력에는 별도 6 V 전원의 +와 −를 연결한다. 모터 6 V를 끈 상태에서 배선을 점검하고 비트스트림을 올린다.

## 실행

1. Vivado Hardware Manager에서 Basys3를 열고 `.local/real-test-bitstream-dc/real_test_demo.bit`를 FPGA에 프로그램한다.
2. Windows에서 이 README가 들어 있는 `demo/real-test-switch` 작업 폴더를 열고 Basys3 COM 번호를 찾는다. 아래 명령의 `COM3`는 실제 Windows 장치 번호로 바꾼다.

```powershell
.\.local\real-test-python\Scripts\python.exe -m serial.tools.list_ports
.\.local\real-test-python\Scripts\python.exe -m backend.tcp_real_test_demo --serial COM3
```

3. 별도 PowerShell에서 Qt를 연다.

```powershell
$env:Path = 'C:\msys64\ucrt64\bin;' + $env:Path
.\.local\real-test-qt\qt.exe --host 127.0.0.1 --port 15008
```

4. TEST에서 Basys3 `BTNL`을 한 번 누른다. 입력 전이가 2초간 표시된 뒤 2초간 같은 A/B 레벨이 유지되고 Qt에 **파형 재생 완료**가 표시된다.
5. 6 V를 인가하기 전에 JA3가 TEST와 버튼 미입력 상태에서 LOW인지 확인한다. REAL에서 `BTNL`을 누르고 있는 동안 최대 1초간 JA3가 HIGH로 유지된다. Qt에는 실제 엔코더 A/B의 3.2 ms 구간이 약 0.6초 간격으로 갱신된다. 버튼을 떼면 마지막으로 전이가 관측된 파형을 유지한다. 버튼을 떼거나 `BTNR`을 누르면 PWM이 꺼진다. `SW15`는 리셋이며 평상시 아래(OFF)로 둔다. 다시 구동하려면 `BTNL`을 완전히 뗀 뒤 누른다. `LD0`는 PWM 출력 허용 중 켜진다.

## 발표 순서 · 약 30초

발표 전에 Qt의 **FPGA USB 수신**, Basys3의 `SW15=OFF`, 모드 스위치에 따른 Qt 표시, 6 V 모터 전원을 확인한다.

1. **REAL** — 왼쪽 `BTNL`을 약 0.5~1초 누르고 뗀다. 모터 회전과 정지를 보여준 뒤, Qt에 남은 실제 엔코더 A/B 파형을 2초 정도 보여준다.
2. **TEST** — 스위치를 TEST로 바꾸고 Qt 모드가 바뀐 뒤 `BTNL`을 한 번 누른다. 정상 A/B 전이 2초, 마지막 레벨 유지 2초가 이어진다. Qt 우측 아래에는 진행 단계가, 그래프에는 2초 전이 중단 위치가 표시된다. 중단은 오른쪽 `BTNR`이다.
3. **마무리** — `파형 재생 완료` 상태에서 평평한 구간을 가리킨다. “엔코더 A/B 값이 더 이상 바뀌지 않는 상황을 FPGA로 재현했습니다.” 실물 진단 판정과 전체 시스템 통합은 별도 검증 범위다.

## 재빌드

```powershell
vivado -mode batch -source fpga/real-test-demo/build.tcl -tclargs .local/real-test-bitstream-dc
py -3 -m venv .local/real-test-python
.\.local\real-test-python\Scripts\python.exe -m pip install pyserial
```

Qt는 기존 `qt/CMakeLists.txt`를 Qt 6 Desktop Kit로 빌드한다. Qt Creator에서 실행할 때도 `--host 127.0.0.1 --port 15008`을 실행 인수에 넣는다.

## PC 연동 검사

보드 없이 시험할 때는 첫 PowerShell에서 `$env:PYTHONPATH = (Get-Location).Path`를 설정한 뒤 `py -3 tests/real_test_uart_fixture.py`를 실행한다. 두 번째 PowerShell에서 `$env:CAN_DO_REAL_TEST_PORT = '15108'`을 설정하고 Qt 빌드 폴더의 `tcp_dashboard_check.exe realTestDemoInterop`을 실행한다. 시리얼 프레임 분할·체크섬 오류 처리와 Qt의 REAL·TEST 표시, 읽기 전용 동작, USB 수신 만료를 확인한다.
