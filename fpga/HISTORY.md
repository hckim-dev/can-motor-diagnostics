# FPGA 개발 기록

## 2026-12-10 · REAL 시연 PWM 듀티 조정

- **근거와 변경** — 실물 MDD3A 자체 버튼으로 모터가 돌지만 Basys3 버튼의 25% PWM에서는 기동하지 않아, REAL 듀티를 50%로 조정했다.
- **검증** — XSim에서 50% 듀티, 버튼 해제 뒤 재구동, 3초 제한, TEST 전환 시 PWM 차단을 확인했다. Vivado 합성·배치·배선 및 비트스트림 생성에 성공했다. 변경 버전의 실물 기동은 확인 대기다. [실행 절차](real-test-demo/README.md)

- **실물 후속 확인** — 50% PWM에서는 소리만 나고 회전하지 않았다. JA3를 최대 1초 동안 연속 HIGH로 구동하는 파일을 사용한 뒤 사용자가 모터 회전과 Qt의 실제 A/B 표시를 확인했다. 검증된 값을 시연 기본값으로 반영하고, XSim에서 구동과 재시작, 모드 전환·버튼 해제·시간 제한에 따른 출력 차단을 다시 확인했다.

- **재현 절차 확인** — 초기 Windows 빌드와 연동 검사를 README에 정리했다. 새 출력 디렉터리에서 Vivado 비트스트림과 UCRT64 Qt 빌드를 생성했고, Qt 회귀 3개와 UART–Qt 연동 검사를 확인했다.

## 2026-12-09 · Basys3 REAL/TEST 직결 시연

- **변경** — Basys3에서 REAL 스위치와 엔코더를 읽고, TEST에서는 2초 뒤 전이를 멈추는 A/B를 생성한다. 모터는 REAL 버튼을 누르고 있는 동안 25% PWM을 최대 3초 출력한다. Windows 중계기와 Qt는 USB를 통해 두 모드의 파형을 읽기 전용으로 표시한다. [결선 및 실행](real-test-demo/README.md).
- **검증** — Vivado XSim에서 TEST 파형 유지, REAL 버튼 해제·시간 제한, 모드 변경, UART 프레임을 확인했다. Vivado 배선 후 WNS 3.698 ns, WHS 0.122 ns이며 bitstream 생성에 성공했다. Qt 회귀 3개와 UART 입력을 사용한 Qt REAL/TEST/수신 만료 연동 검사를 통과했다. 보드 다운로드와 모터·엔코더 실물 확인은 남아 있다.
- **재검토** — 구동 중 TEST 전환과 리셋에서 PWM 차단, 외부 A/B 입력 변화의 샘플 반영을 XSim으로 확인했다. UART 수신 중단 이후의 미완성 프레임과 모순된 완료 상태를 거부하고, Qt에는 PWM 출력과 엔코더 관측을 구분해 표시한다. Qt 회귀와 UART–Qt 연동을 재검증했다.

## 2026-12-08 · 발표용 NO_EDGE 파형 생성

- **근거** — [파형 생성 스크립트](no-edge-video/generate.ps1), [로컬 재생 설정](README.md).
- **판단과 변경** — Basys3 로컬 모드를 실행해 2초의 누락 주입 전후를 확대했다. 7초 종료까지 A/B 레벨이 유지된다는 설명을 영상과 정지 이미지에 표시한다.
- **검증** — Vivado XSim에서 ROM 전이 2,840개의 시각·A/B 값, 2초 HOLD 및 7초 종료를 대조했다. FPGA 회귀 시험과 1080p H.264 영상 디코딩 검사를 통과했다.

## 2026-12-04 · 실측 재생 소스 master 업로드 범위

- **담당·근거** — 사용자가 `master`에서 `origin`으로 푸시하도록 요청한 뒤 소스만 올리도록 범위를 지정했다.
- **판단과 변경** — RTL·필수 ROM·변환 도구·테스트·XPR·README/HISTORY를 반영한다. 원본 측정 CSV, 로컬 manifest, bitstream·MCS·PRM 및 Vivado 생성 파일은 제외한다. 원본 없이도 제공된 ROM으로 합성·RTL 검사가 가능하며, 원본 파일 대조 Python 검사만 원본이 없을 때 이유를 표시하고 SKIP하도록 했다. CSV를 로컬에 제공하면 기존 전체 전이 대조를 그대로 실행한다.
- **검증 범위** — 기존 기록의 시뮬레이션·합성·배선·bitgen·다운로드 및 UART 결과를 보존한다. 실제 A/B 파형과 STM32 실측 파형 진단 연동은 미검증 상태다.

## 2026-12-04 · Basys3 다운로드와 실물 UART 확인

- **담당·근거** — 사용자가 모터 전원 차단과 JA1/JA2의 STM32/MUX 분리 확인에 동의해 새 bitstream 다운로드를 진행했다. 영구 플래시 파일과 기존 `basys3.mcs`는 변경하지 않았다.
- **보드 설정** — Vivado 2021.2에서 이전에 확인한 Basys3 `xc7a35t_0`에 `.local/pwm-profile/measured_top.bit`를 `program_hw_devices`로 다운로드했다. 첫 스크립트는 다운로드 후 이 버전에 없는 DONE 속성을 조회해 종료됐다. 재다운로드 없이 속성 목록을 조회해 올바른 `BIT13_DONE_INTERNAL_SIGNAL_STATUS=1`, `BIT14_DONE_PIN=1`, `BIT04_END_OF_STARTUP_(EOS)_STATUS=1`, `BIT00_CRC_ERROR=0`을 확인했다. 확인 스크립트의 속성 이름도 바로잡았다.
- **실물 UART** — Windows FTDI 장치 식별자로 같은 Basys3의 COM3을 확인하고 115200 8N1에서 2.5초 동안 551바이트를 읽었다. 기존 `backend.fpga_uart` 수신기로 해석해 완전한 STATUS 25개에서 CRC 및 연속 순번 검사를 PASS하고 FPGA tick 차분이 모두 100000 us임을 확인했다. 캡처 끝의 1바이트는 프레임 중간에 읽기를 끝낸 잔여 데이터로 완전 프레임 검사에서 제외했다. STATUS flags=3으로 READY/DIAG HIGH가 기록됐으나 분리된 입력의 실제 구동원은 확인하지 않았으므로 STM32 결선·진단 상태의 PASS로 해석하지 않는다.
- **다음 검증 요청** — 다운로드·설정 완료·실물 UART는 확인했으나 계측기 제어 수단이 없어 A/B 파형을 직접 측정하지 않았다. FPGA 담당자는 SW14 ON, SW13 OFF/SW12 ON에서 BTNL을 눌러 JA1/JA2의 NORMAL 7초를 캡처하고, NO_EDGE·GAP_500도 별도 캡처해 원본 전이·2초 주입·500ms 복귀·종료를 대조한다. 기록은 `.local/pwm-profile/program*.log`, `board_uart.bin`, `board_uart.jsonl`, `board_uart_summary.json`에 있다.

## 2026-12-04 · 실측 프로파일 bitstream 생성과 보드 인식

- **담당·근거** — 사용자가 새 bitstream 생성과 실물 검증을 요청했다. 현재 RTL·ROM 파일이 검증된 배선 체크포인트보다 새로 변경되지 않았음을 확인하고 해당 체크포인트를 사용했다.
- **생성 결과** — Vivado 2021.2의 `open_checkpoint measured_top_routed.dcp`, `write_bitstream -force measured_top.bit`가 성공했다. 첫 제한 환경 실행은 출력 폴더 쓰기 권한 오류로 중단되어 허용된 실행 환경에서 재실행했다. 생성 파일은 `.local/pwm-profile/measured_top.bit`, 크기 899857바이트, SHA-256 `ACA68EE3748EFC2DC1993316E556F2C54AB75F7DA739774BFB0BA1FCE45BD2C9`다. bitgen 오류 0건, 기존 BRAM 비동기 리셋 관련 DRC 등 경고 21건을 확인했다.
- **실물 연결 확인** — 로컬 Vivado hw_server에서 Digilent 하드웨어 타깃을 열어 `xc7a35t_0`를 확인하고 닫았다. 이는 JTAG 연결 확인이며 새 설계 다운로드·출력 파형 검증 PASS는 아니다.
- **미실행·다음 확인** — 사용자에게 모터 전원 차단과 JA1/JA2의 STM32/MUX 분리 및 로직 분석기 연결 상태를 질문했으나 이 기록 시점에는 답을 받지 못했다. 보드 프로그래밍, 버튼 조작, 로직 분석기 캡처·원본 비교와 STM32 연동은 미실행이다. 준비 상태 확인 후 새 bitstream을 다운로드하고 NORMAL·NO_EDGE·GAP의 출력 시간을 실측한다.

## 2026-12-04 · PWM 25/75 실측 엔코더 로컬 재생

- **담당·근거** — 사용자는 `pwm.csv`를 최종 입력으로 지정하고 PWM 25로 2초, 75로 5초 구동한 파형을 모조 시나리오로 구현하도록 요청했다. PB3(SCLK)=엔코더 A, PB4(MISO)=엔코더 B 연결을 사용자에게 확인했다. 기존 `pwm225575.csv`와 bitstream·Vivado 임시 산출물은 변경하지 않았다. 단일 에이전트가 구현·검증했으며 실물 측정은 수행하지 않았다.
- **원본 분석** — CSV는 8.816640초이고 첫 A/B 전이는 0.180806375초의 01→00이다. 이 시점을 재생 원점으로 삼아 이후 7초의 26,655개 전이를 추출했다. PB3/PB4 외의 채널은 고정 상태다. 원본 PWM 명령선은 없어 정확한 25→75 명령 시각은 확인할 수 없으며, 2초 주입은 사용자 조건에 맞춘 시나리오 경계다. 측정 위상은 기존 00→01→11→10 기본 파형과 반대이고 원본 채널 방향을 보존했다. RPM 환산용 회전당 카운트는 미확정이다.
- **판단과 변경** — 기존 STM32 배치의 20 Hz 준비·시험 계약은 보존하고 SW14 ON 로컬 시나리오에만 실측 재생을 적용했다. `captured_encoder.v`는 동기식 ROM에서 A/B 상태와 절대 전이 시간을 읽고, START 재시작·HOLD·다음 전이 즉시 RESUME·끝 상태 유지·IDLE/리셋 00 복귀를 수행한다. 기존 `encoder_ab`·UART·계측·입력·FND RTL과 핀 배정은 유지했다. `scenario_ctrl`에는 기존값을 기본으로 하는 로컬 시간 파라미터만 추가하고 Top에서 2초 주입·7초 NORMAL/NO_EDGE 종료·7.5초 GAP 종료를 지정했다. GAP은 500 ms 동안 재생을 멈춘 뒤 다음 실측 전이부터 이어간다. 로컬 재생은 UART 시험 회차 이벤트를 만들지 않는다.
- **재현·산출물** — `python fpga/build_pwm_profile.py`가 원본을 검증해 100 MHz용 `pwm_profile.mem`과 출처 SHA-256·채널·조건·원점·방향·한계를 담은 `pwm_profile.json`을 생성한다. 절대 전이 시각을 가장 가까운 10 ns로 반올림해 최대 5 ns 오차로 만들며, 짧은 펄스나 역방향 전이를 임의 필터링하지 않는다. 부팅 전 무전이와 선택한 7초 이후는 재생에서 제외하고 원본 파일은 보존한다. ROM·RTL·벤치의 XPR 등록, 기존 실행 스크립트의 ROM 복사와 새 벤치 목록, README 재생 조작을 반영했다.
- **시뮬레이션** — `python -m unittest discover -s fpga -p test_pwm_profile.py`의 정상 변환·잘못된 입력 거부·실측 전이 전체 대조 3개 검사 PASS. Icarus의 `tb_captured_encoder`는 ROM 전체 26,655개 전이 전후의 출력과 10 ns 격자 시각, 마지막 상태 유지, HOLD/RESUME·리셋 PASS. 긴 유휴 카운터만 점프하므로 실제 7초 전체의 매 100 MHz 클록을 시뮬레이션한 결과는 아니다. `tb_local_profile`은 실제 Top의 출력 선택·2초 주입·7초 종료·500 ms 복귀·7.5초 종료·모드 해제와 배치 격리를 PASS했다. 기존 `tb_top_integrated`, `tb_input_test_control`, `tb_board_controls`, `tb_event_scheduler`, `tb_fnd_controller`도 PASS했다. XPR 소스 존재·XML, PowerShell 구문, git diff --check를 확인했다.
- **합성·타이밍** — Vivado 2021.2, xc7a35tcpg236-1, 저장소 XDC로 합성·opt/place/route PASS. ROM 초기화 파일 읽기 성공과 Block RAM 34/50, LUT 3961/20800 사용을 확인했다. 배선 후 WNS=0.771 ns, TNS=0, WHS=0.061 ns, THS=0이다. DRC 오류는 0건이나 비동기 reset_sync가 기존 UART FIFO와 새 ROM의 BRAM 제어에 도달한다는 REQP-1839 경고 20건과 보고 개수 제한 경고 1건이 있다. 리셋 구조는 이번 범위에서 변경하지 않았으며 무경고 통과로 보고하지 않는다. 로그·보고서·배선 체크포인트는 `.local/pwm-profile/`에 보관했다.
- **다음 검증 요청** — 새 bitstream 생성·다운로드와 실제 7초 파형 재측정은 미실행이다. FPGA 담당자는 JA1/JA2를 로직 분석기로 측정해 원본과 전이 간격·방향·정지/복귀를 대조한다. STM32 진단 연동에 이 실측 파형을 적용하는 작업과 외부 I/O 타이밍 검증은 이번 범위에 포함하지 않았다.

## 2026-12-03 · UART 기준 구간의 시작 시각 정렬

- **담당·근거** — 사용자 요청으로 READY·STOP·리셋 경계와 UART 시험 시각을 v1.5 C8 및 Jetson 판정 코드에 대조했다. 한 에이전트가 수정과 검증을 수행했다.
- **문제** — READY로 회차를 수락하는 클록에 µs 카운터가 증가하면 제어 시각보다 BASELINE_START 프레임 시각이 1µs 늦었다. 기본 시험에서 Jetson이 관측하는 기준 구간이 999,999µs로 짧아지고 `BASELINE_INCOMPLETE`가 되는 것을 재현했다.
- **판단과 변경** — 제어기의 기준 시각을 A/B 초기화와 BASELINE_START를 캡처하는 클록에 맞췄다. 기존 통합 벤치에서 READY 수락과 µs 증가를 겹치게 하고 UART 기준·관측 구간 길이를 검사한다.
- **검증** — 최신 master로 임시 병합해 충돌 없이 Icarus 활성 벤치 6개와 Backend 197개를 통과했다. UART 프레임 52개를 Jetson에 분할 입력했고, 100MHz 분주기의 100개 시작 위상에서 축소 구간의 UART 시각과 GAP 파형을 확인했다. 모의 CAN 판정에서는 기준 구간 999,999µs에 `BASELINE_INCOMPLETE`, 1,000,000µs에 `NORMAL_CONFIRMED`가 나왔다.
- **다음 검증 요청** — FPGA 담당자는 Vivado 합성·타이밍과 보드의 실제 UART 기준·관측 시각을 확인한다. 보존용 벤치의 기존 실패는 이전 기록을 따른다.

## 2026-12-03 · STOP 우선 처리와 리셋·READY 경계 재검토

- **담당·근거** — 사용자 요청으로 `c03a0c0` 기준 FPGA 활성 소스, 시스템 설계서 v1.5 C8, 병합 대상 및 Jetson 수신 호환성을 재검토했다. 한 에이전트가 수정과 검증을 수행했다.
- **문제** — 모드 변경과 동시에 누른 STOP이 무시되고 다른 스위치가 반복해서 바뀌면 STOP 안정 확인이 늦어졌다. READY가 다시 하강할 때마다 DIAG 유예가 늘어났다. 보드 스위치 리셋은 모든 하위 블록에 바로 전달돼 해제가 클록과 비동기였다.
- **판단과 변경** — STOP을 독립적으로 디바운스하고, 중단 버튼이 눌린 동안 새 시작을 차단한다. DIAG 없이 READY가 반복 하강하면 첫 하강에서 시작한 2ms 유예를 적용한다. FPGA 구성 직후 초기 리셋을 걸고 외부 리셋 해제를 2클록으로 동기화한다.
- **검증** — 최신 원격 master의 임시 병합본에서 충돌이 없었다. Icarus 활성 벤치 6개, 초기 리셋과 기본 100ms STATUS·오류 비트 시험, FPGA UART 52프레임을 받은 Jetson 수신기, Backend 전체 197개 테스트가 통과했다. XPR 활성 RTL 13개와 XDC 포트 40개 및 10 ns 클록을 대조했다.
- **다음 검증 요청** — FPGA 담당자는 Vivado 합성·타이밍과 실물 STOP·리셋·READY/DIAG 동작을 확인한다. 보존용 벤치의 기존 실패와 미확정 UART 명령 수신은 앞선 기록을 따른다.

## 2026-12-03 · 병합 전 FPGA 경계 동작 검토

- **담당·근거** — 사용자 요청으로 `d2ba96e` 기준의 Vivado 활성 RTL과 XDC, 시스템 설계서 v1.5 C8, RTL 벤치와 Jetson 수신 호환성을 검토했다. 한 에이전트가 수정과 검증을 수행했다.
- **문제** — A/B 예정 전이가 GAP 시작보다 먼저 나와 복귀 위상이 어긋났다. 짧은 기준 구간·NORMAL DIAG가 UART에 남지 않았으며, END와 겹친 READY 하강은 DIAG 유예를 건너뛸 수 있었다. FND 벤치는 초기 조합 입력이 바뀌기 전에 검사해 Icarus에서 실패했다.
- **판단과 변경** — 고장 주입 경계에 HOLD를 우선 적용한다. 비계측 DIAG 상승은 지연 유효 비트 없이 보고하고, END 예정 시점의 READY 하강은 DIAG 유예를 적용해 종료 또는 중단으로 분류한다. READY·DIAG 동기화 레지스터에 `ASYNC_REG`를 지정하고 FND 벤치 입력 초기화를 수정했다.
- **검증** — Icarus 활성 벤치 6개 통과. 별도 100 MHz 시뮬레이션에서 µs 분주기의 100개 시작 위상을 순회해 HOLD에서 A/B=10, 복귀에서 00을 확인했다. XPR 활성 RTL 13개와 10 ns 클록·XDC 포트 40개를 대조했다. 통합 벤치의 UART 52프레임을 Jetson에 분할 입력해 오류 없이 수신했고 Backend 회귀 197개가 통과했다. 보존용 `top_tb`의 계층 참조 및 미연결 코어 `tb_fpga_test_core`의 기존 실패는 남아 있다.
- **다음 검증 요청** — FPGA 담당자는 Vivado 합성·타이밍 및 새 bitstream의 A/B·READY·DIAG 실측을 확인한다. 이번 검증은 Icarus와 Jetson의 모의 입력에서 실행했다.

## 2026-12-03 · FPGA UART 상태 보고와 회차 경계 수정

- **담당·근거** — 사용자 요청으로 FPGA 브랜치 `8d7b08e`의 보드 Top을 시스템 설계서 v1.5 C8 및 Jetson UART 수신기와 대조했다. 한 에이전트가 구현과 검증을 수행했다.
- **문제** — 주기 STATUS가 없고 NORMAL의 관측 시작 이벤트가 누락됐다. 첫 READY 대기 중 중단하면 회차 0의 ABORT를 보냈고, 회차 사이 중단하면 직전 END 뒤에 ABORT를 추가했다.
- **판단과 변경** — 부팅 직후와 100ms 주기로 STATUS를 보내고, 송신이 밀리면 시험 이벤트가 먼저 전달되도록 했다. STATUS는 열린 회차가 없을 때 phase와 scenario를 0으로 보고하고 마지막 run_seq를 유지한다. NORMAL은 파형을 유지하면서 INJECT를 보내며, 중단은 열린 회차에만 ABORT를 남긴다. 22바이트 UART 송신 형식과 XPR/XDC를 유지했다.
- **검증** — Icarus Verilog 11.0에서 XPR 활성 소스 기준 통합 벤치와 UART 파이프라인·이벤트 스케줄러·보드 입력·시험 제어 벤치 4개를 통과했다. 별도 시뮬레이션에서 기본 100ms STATUS 주기와 overflow 플래그 지속 보고를 확인했다. 통합 벤치가 출력한 STATUS 14개와 시험 이벤트 19개를 조각내 Jetson UART 수신기에 입력했고, CRC·순번·회차 오류가 없었다. Jetson FPGA 수신·복구 및 판정 테스트 58개도 통과했다. 보존용 `top_tb`는 기존 브랜치에서도 현 Top의 계층 이름을 찾지 못해 컴파일에 실패했다.
- **다음 검증 요청** — FPGA 담당자는 Vivado 합성·배치·배선 후 새 bitstream을 로드해 STATUS 실측 주기와 STM32 READY·DIAG 연동을 확인한다. 실물 및 별도 독립 검증은 미실행이다.

## 2026-12-02 · FPGA 단독 동작 확인과 브랜치 업로드

- **담당·근거** — 사용자가 현재 하드웨어에서 정상 동작한다고 보고하고 `hckim-dev/can-motor-diagnostics`의 `FPGA` 브랜치 업로드를 요청했다. STM32 연결 검증은 다음 날 진행할 예정이라고 밝혔다.
- **검증 상태** — FPGA 단독 보드 동작은 사용자 확인 결과로 기록한다. 실제 계측 파형·주기·UART 로그는 이번 보고에 제공되지 않았으므로 수치 검증 완료로 확대하지 않는다. 앞선 Icarus 통합·입력·스케줄러 검사와 Vivado 합성·배치·배선 결과는 위 관련 기록을 따른다. STM32 READY/DIAG 연동은 미실행이다.
- **업로드 범위** — FPGA RTL, 신규 검증 벤치, XPR/XDC, 실행 스크립트와 README/HISTORY만 반영한다. `.local/`, Vivado `.str`·로그·캐시·생성 bitstream은 업로드에서 제외한다. 원격의 기존 핀 배정과 개발 기록을 보존해 통합한다. 커밋 제목은 짧은 한국어로 작성한다.
- **다음 검증 요청** — Verification Engineer는 STM32 실제 GPIO·공통 GND와 TEST 지그 연결을 확인하고 NORMAL → NO_EDGE → GAP_500의 READY 재상승·DIAG 지연 및 UART 이벤트를 검증한다. 이번 사용자 보고는 해당 연동 검증의 PASS를 뜻하지 않는다.

## 2026-12-02 · Vivado 누락 소스 등록 재정리

- **담당·근거** — 사용자가 Vivado의 `basys3_output_path.v`와 `timebases.v` 누락 오류를 보고했다. 디스크 XPR을 재확인하니 해당 등록이 남아 있고 `board_controls.v` 등록 및 새 simulation top 설정도 빠져 있었다. 이전 Vivado 세션 저장에 의한 복원 가능성은 있지만 저장 주체는 확인하지 않았다.
- **판단과 변경** — 미사용 basys3_output_path 등록을 제거하고 timebases를 실제 timebase로 교체했다. board_controls 및 새 벤치 3개 등록과 `tb_top_integrated` 기본 simulation top을 복구했다. RTL은 변경하지 않았다.
- **검증** — XPR XML 파싱, 등록된 모든 설계 소스의 실제 파일 존재, 해당 소스 목록을 사용한 Icarus 통합 시뮬레이션과 git diff --check를 PASS했다. 열려 있는 Vivado 세션의 프로젝트 재로드와 새 bitstream 생성은 사용자 환경에서 후속 확인한다.

## 2026-12-02 · 기존 시험 모듈의 보드 Top 연결

- **담당·근거** — 사용자가 Ponytail 방식으로 A/B 출력·시험 제어·DIAG 계측을 Top에 연결하되 기존 코드를 최대한 보존하도록 요청했다. `FPGA_모듈구조.md`, v1.5 로컬 조작 명세, 기존 RTL·XPR·XDC를 대조했다. 한 에이전트가 구현과 검증을 수행했으며 별도 독립 검증자는 없다.
- **판단과 변경** — `scenario_ctrl`, `encoder_ab`, `diag_capture`, `input_conditioner`, FND와 UART 파이프라인의 원본 RTL은 변경하지 않았다. Top에 기존 모듈을 연결하고 실제 `timebase.v`를 등록했다. timebase에는 기존 기본 100 MHz 동작을 유지하는 주파수 파라미터만 추가했다. 기존 FND·UART 연결을 재사용하고, 20 ms 입력 안정화와 같은 클록 이벤트 보존에 필요한 `board_controls`·`event_scheduler`만 추가했다. 이벤트 발생 시 회차·시나리오·시각을 보존하며 DIAG/END 경계에서는 DIAG가 먼저 전송된다.
- **보드 계약** — 최신 원격 XDC의 SW12/13/14 및 BTNL/BTNR 매핑을 반영하고 JA1/J1=A, JA2/L2=B, JB1/A14=READY, JB2/A16=DIAG를 연결했다. UART 시작·중단 명령은 미확정이므로 임시 보드 조작으로 SW14 OFF에서 BTNL/BTNR이 배치 시작/중단 펄스를 공급한다. SW14 ON에서는 기존 제어기의 로컬 파형 모드와 SW13/12 선택을 사용한다. 이는 UART 명령 파서 구현이나 v1.5 UART 제어 완료를 뜻하지 않는다. 주기 STATUS 송신은 추가하지 않았다.
- **시뮬레이션** — Icarus Verilog 12.0의 `iverilog -g2012 -Wall -s <bench>`와 `vvp`로 `tb_top_integrated`, `tb_event_scheduler`, `tb_board_controls`를 PASS했다. 통합 벤치는 정상 4상 전이, 세 시나리오 순서, READY 재상승, DIAG 유예·지연 계측, DIAG와 READY 하강의 END 동시 도착, 이전 시나리오 END 보존, 12개 UART 프레임의 순번·데이터·CRC, STOP 및 로컬 모드 진입/종료를 검사한다. 스케줄러는 동시 입력·송신 정체·포화 동시 읽기/쓰기·overflow·리셋, 입력 처리는 바운스·장시간 눌림·모드 진입 시 눌린 버튼 무시를 검사한다. XPR의 활성 소스 목록으로도 통합 시뮬레이션을 PASS했다. 기존 독립 Top 테스트는 보존하고 Vivado 기본 simulation top을 새 벤치로 변경했다.
- **합성·타이밍** — Vivado 2021.2, `xc7a35tcpg236-1`, 저장소 XDC의 10 ns 클록으로 합성·opt/place/route를 실행했다. 첫 실행은 임시 폴더 접근 오류로 중단되어 허용된 실행 환경에서 재실행했다. 초기 이벤트 버퍼는 타이밍 여유가 부족해 수용 개수를 매번 포화 계산하던 경로를 병렬 수용 위치 계산으로 줄였고, 수정본 합성·배치·배선에서 WNS=1.065 ns, TNS=0, WHS=0.078 ns, THS=0, DRC 위반 0건을 확인했다. 내부 unconstrained endpoint는 0이며 외부 input/output delay는 지정하지 않은 상태다. 로그·체크포인트·보고서는 `.local/fpga-top-integration/`에 있다.
- **한계·다음 검증 요청** — 기존 독립 코어 CRC와 단위 벤치 초기화/검사 시점 문제는 수정하지 않았다. 전체 기존 단위 테스트 통과를 주장하지 않는다. bitstream 생성·다운로드·실물 A/B 주기와 GAP 간격·STM32 결선·외부 GPIO 타이밍 검증은 미실행이다. 다음 담당 Verification Engineer는 새 bitstream으로 v1.5 로컬 관측 절차와 STM32 READY/DIAG 연동을 확인하고 PM에게 실측 근거를 제출한다.

## 2026-12-02 · 누락 timebases 등록 제거

- **담당·근거** — 사용자가 실제 `timebase.v`를 보존하고 검증 후 잘못된 `timebases.v` 등록을 제거하도록 요청했다.
- **판단과 변경** — `timebases.v`는 XPR에 AutoDisabled로 등록되어 있으나 파일이 없고, 현재 Top에도 timebase 인스턴스가 없다. XPR의 해당 File 항목만 제거했다. 실제 `timebase.v`, 기존 Top 및 사용자 XPR 변경은 보존했다. 다른 누락 파일 등록은 이번 범위에서 변경하지 않았다.
- **검증** — Icarus Verilog에서 `.local/fpga-review/tb_timebase_check.v`로 실제 timebase의 100클록 주기 틱, 350클록 동안의 마이크로초 카운터 및 리셋 PASS. 제거 전 Top 컴파일 PASS, 제거 후 XPR의 AutoDisabled가 아닌 실제 등록 소스로 Top 컴파일 PASS. event_uart_pipeline_tb의 FIFO·overflow·골든 프레임·CRC·UART 회귀 PASS. XPR XML 읽기, 잘못된 등록 제거, 실제 파일 보존과 git diff --check를 확인했다. Vivado 합성·구현·실물 보드 및 기존 실패 벤치 전체 정상화는 이번에 확인하지 않았다.

## 2026-12-02 · 실패 원인 분리와 코어 CRC 오류 재현

- **담당·근거** — 사용자가 RTL 문제 여부를 추가 확인하도록 요청했다. 원본 RTL·벤치는 보존하고 `.local/fpga-review/`의 벤치 복사본만 계측했다.
- **검증** — Icarus에서 FND 입력을 리셋 해제 후 1→0으로 명시적으로 변화시키자 FND 벤치 전체가 PASS했다. 기존 초기 S 실패는 해당 시뮬레이터의 초기 조합 논리 평가와 관련된 현상이며 보드 결함으로 확정하지 않는다. 입력·시험제어 추적에서 200 ns START/00, 230 ns RUN/01을 확인했으나 원본은 236 ns에 00을 요구한다. 이 검사만 실제 시점의 01로 바꾼 복사본에서는 다음 END 검사에서 phase=3, end_count=0, elapsed=91로 실패했다. END 펄스를 다음 클록에 집계하기 전 검사하는 시점도 확인했다. 전체 입력·시험제어 PASS는 확인하지 않았다.
- **원인 분리** — 기존 코어 벤치의 DIAG는 동기화 후 74 us에 도착하는데 그때 코어는 이미 WAIT_READY였다. 복사본에서 DIAG 입력을 3 us 앞당기면 NORMAL·NO_EDGE·GAP_500 및 DIAG 검사 전체가 PASS했다.
- **RTL 결함** — 같은 코어 실행에서 첫 프레임의 실제 데이터 바이트로 CRC를 재계산하면 `93f3`, 코어가 생성한 CRC는 `63c2`였다. `fpga_test_core.v`의 CRC 루프는 k=2에서 버전 바이트 1 대신 기본값 0을 사용한다. 이 코어는 현재 보드 Top에는 연결되지 않는다. 보드 Top이 사용하는 별도 event_uart_pipeline의 기존 CRC 골든 벡터 검증은 PASS한 상태다. 원본 코드는 수정하지 않았으며 Vivado·실물 검증은 미실행이다.

## 2026-12-02 · FPGA 통합 상태 읽기 전용 검증

- **담당·근거** — 사용자 요청으로 코드 수정 없이 HEAD `74466dd`와 작업 트리의 `top.v` 인스턴스 이름 변경을 검토했다. RTL과 테스트벤치는 변경하지 않았다.
- **판단과 변경** — 현재 `top`은 FND·이벤트 UART 독립 시험용이며 `scenario_ctrl`, `encoder_ab`, `diag_capture`, `fpga_test_core`를 연결하지 않는다. 검증 산출물은 `.local/fpga-review/`에 생성했다.
- **검증** — Icarus Verilog 12.0에서 전체 RTL을 입력으로 `iverilog -g2012 -Wall -s <벤치명> -o .local/fpga-review/<벤치명>.vvp`로 컴파일하고 `vvp`로 실행했다. `event_uart_pipeline_tb`는 FIFO·overflow·22바이트 골든 프레임·CRC·UART 8N1 PASS. `top_tb`는 기존 `dut.board_display` 계층 참조를 찾지 못해 elaboration 실패. `tb_fnd_controller`는 26 ns에 STOP/S 기대 `92`, 실제 `ff`로 실패. `tb_input_test_control`은 236 ns에 `encoder did not start at 00`로 실패. `tb_fpga_test_core`는 76.5 us에 `DIAG edge was not captured`로 실패했다. 후자의 세 실패는 RTL과 테스트벤치 중 원인 분리가 추가로 필요하다. Vivado 합성·타이밍·실물 보드 검증은 미실행이다.

## 2026-12-02 · Basys3 테스트 스위치·버튼 핀 제약

- **담당·근거** — 사용자 요청, [v1.5 로컬 파형 명세](../docs/FPGA_구현_스펙_v1.5.md), 현재 Vivado `top` 포트 선언, Basys3 보드 핀 할당.
- **판단과 변경** — XDC의 스위치·버튼 구간만 수정했다. 현재 `top` 포트와 맞춰 SW12/13/14를 `sw[0]/sw[1]/sw[2]`, BTNL/BTNR을 `btnU/btnD`에 할당했다. 나머지 클록, 리셋, LED, FND 및 PMOD 제약은 변경하지 않았다.
- **검증** — XDC/RTL 포트 이름과 Basys3 핀 번호를 정적으로 대조했다. Vivado 제약 로드, 구현 및 보드 동작 검증은 미실행이다. 현재 `top`의 버튼·스위치 기능은 로컬 파형 제어기와 통합되어 있지 않으므로, 실제 파형 제어 시험에는 RTL 통합이 추가로 필요하다.

## 2026-12-02 · FPGA v1.5 코드와 보드 연결 검토

- **담당·근거** — 사용자 검토 요청, [v1.5 명세](../docs/FPGA_구현_스펙_v1.5.md), 현재 RTL·XDC·XPR와 `tb_input_test_control.v`.
- **판단** — 코어의 배치 제어와 로컬 모드 분기는 작성되어 있다. Vivado의 활성 `top`은 FND와 UART 송신용 독립 시험 경로다. v1.5의 보드 입력 처리, 제어기·A/B 출력 연결과 UART 수신 시작·중단 경로는 통합되지 않았다.
- **검증** — Vivado 2020.2에서 단위 벤치 `xvlog`와 정적 elaboration을 확인했다. `xelab` 생성 C 컴파일이 `XSIM 43-3409`로 실패해 동작 시뮬레이션과 보드 확인은 미실행이다.

## 2026-12-02 · 입력·시험제어 및 테스트벤치 검토용 푸시

- **판단과 변경** — 사용자는 작성된 FPGA 기능과 테스트벤치를 두 사람이 검토할 수 있도록 Git에 올리고, 사용 명령도 기록해 달라고 요청했다. Vivado 임시 시뮬레이션 파일은 검토 대상에서 제외한다.
- **명령 기록** — `git status --short`, `git diff --stat`으로 변경을 확인한 후 아래 명령을 사용한다.

```powershell
git add -A -- fpga ':(exclude)fpga/can_do_encoder_test/can_do_encoder_test.srcs/sim_1/new/xsim.dir/**' ':(exclude)fpga/can_do_encoder_test/can_do_encoder_test.srcs/sim_1/new/*.pb'
git diff --cached --check
git commit -m "입력·시험제어 및 검증 벤치 추가"
git push origin FPGA
```

- **검증 상태** — 테스트벤치 정적 분석은 시도했지만 Vivado 생성 C 컴파일 오류로 동작 시뮬레이션은 수행되지 않았다. 리뷰어는 실행 결과와 Basys3 연동을 별도로 확인해야 한다.

## 2026-12-01 · 시험 제어 RTL과 세 영역 테스트벤치

- **담당·근거** — 사용자 지시와 [모듈 구조](FPGA_모듈구조.md), [구현 스펙 v1.4](../docs/FPGA_구현_스펙_v1.4.md), [로컬 파형 명세 v1.5](../docs/FPGA_구현_스펙_v1.5.md).
- **판단과 변경** — 기존 `input_conditioner.v`는 수정하지 않았다. `scenario_ctrl.v`에 UART 배치 순서, READY/DIAG 유예, STOP, 로컬 파형 조작을 작성하고 `encoder_ab.v`와 `diag_capture.v`를 추가했다. 검증은 입력·시험제어·A/B·DIAG 묶음, Git의 이벤트 FIFO·프레임 파이프라인, Git의 FND RTL 세 영역으로 나눴다. 재현 명령은 `fpga/can_do_encoder_test/run_unit_tests.ps1`에 뒀다.
- **검증** — Vivado 2020.2 `xvlog`가 세 테스트벤치를 모두 분석했고 `xelab`도 각 설계의 정적 elaboration을 마쳤다. 세 테스트 모두 생성 C 파일 컴파일 단계에서 `[XSIM 43-3409]`로 종료되어 동작 시뮬레이션 결과는 없다. Basys3 보드 검증도 미실행이다.

## 2026-12-01 · Basys3 로컬 파형 디버깅 명세

- **담당·근거** — 사용자 요청, 기존 UART 배치 흐름, Basys3 XDC, [FPGA 구현 스펙 v1.5](../docs/FPGA_구현_스펙_v1.5.md).
- **문제** — 기본 통합 시험을 UART로 진행하면서 개별 A/B 파형을 보드에서 바로 재생할 조작이 필요했다.
- **판단과 변경** — SW14로 로컬 모드를 선택하고 SW13·SW12로 파형을 고른다. BTNL·BTNR로 한 회 실행과 중단을 제어한다. UART 배치 중 로컬 모드가 실행을 가로채지 않도록 명세에 적었다.
- **검증** — 후보 핀을 저장소 XDC와 대조했다. RTL·XDC 적용, 시뮬레이션과 실물 검증은 미실행이다.

## 2026-12-01 · 담당 FPGA 모듈 구조 작성

- **담당·근거** — 사용자는 `FPGA_모듈구조.md`의 보드 입력 처리, 시험 제어, A/B 출력, 응답 계측을 본인 담당 범위로 지정했다. 관련 [모듈 구조](FPGA_모듈구조.md)와 [구현 스펙 v1.4](../docs/FPGA_구현_스펙_v1.4.md)를 대조했다.
- **문제** — 입력 동기화·시험 순서·엔코더 파형·응답 시간 계측의 경계가 불명확했고, 자동 배치 흐름과 회차별 시작 명령 설명이 서로 맞지 않았다.
- **판단과 변경** — 네 담당 절에 신호 역할, 상태 전이, 세 시나리오 시간, 응답 지연 캡처 및 확인 항목을 정리했다. 한 번의 배치 시작 요청으로 NORMAL → NO_EDGE → GAP_500을 순서 실행하고 각 회차는 READY 재상승으로 게이트한다. UART 명령 프레임은 미정으로 남겼다.
- **검증** — 시나리오 시간·파형·2 ms 입력 유예·u32 시간 차분을 구현 스펙과 대조했다. RTL 빌드, 시뮬레이션, Basys3 보드 검증은 미실행이다.

### 브랜치 반영 명령 기록

`git status --short`와 `git diff --stat`으로 변경을 확인했다. Vivado 임시 산출물은 스테이징에서 제외했다. 첫 푸시는 원격 브랜치가 앞서 거부되어 fetch/rebase로 통합했다. 최신 독립 테스트 Top과 XPR은 보존하고 로컬 기록·코어를 재적용했다.

```powershell
git add -A -- docs fpga 회로연결.svg ':(exclude)fpga/can_do_encoder_test/can_do_encoder_test.srcs/sim_1/new/xsim.dir/**' ':(exclude)fpga/can_do_encoder_test/can_do_encoder_test.srcs/sim_1/new/*.pb'
git diff --cached --check
git commit -m "FPGA 시험 설계 및 문서 정리"
git push origin FPGA
git fetch origin FPGA
git rebase origin/FPGA
git checkout --ours -- fpga/can_do_encoder_test/can_do_encoder_test.srcs/sources_1/new/top.v fpga/can_do_encoder_test/can_do_encoder_test.xpr
git checkout --ours -- fpga/HISTORY.md
git add -A -- docs fpga 회로연결.svg ':(exclude)fpga/can_do_encoder_test/can_do_encoder_test.srcs/sim_1/new/xsim.dir/**' ':(exclude)fpga/can_do_encoder_test/can_do_encoder_test.srcs/sim_1/new/*.pb'
git -c core.editor=true rebase --continue
git push origin FPGA
```

## 2026-12-01 · UART 프로토콜 외 시험 코어 초안

- **담당·근거** — 사용자 지시: FPGA 시험을 UART 제어 방식으로 진행하고 명령 프로토콜은 미작성으로 남긴 채 나머지 시험 기능을 준비한다. [통신 규격](../docs/protocol.md), [구현 스펙 v1.4](../docs/FPGA_구현_스펙_v1.4.md).
- **판단과 변경** — 확정되지 않은 명령 파서·wire protocol은 추가하지 않고, 파서가 연결될 `batch_start`/`batch_stop` 인터페이스를 갖는 별도 `fpga_test_core`와 축소 시간 테스트벤치를 추가했다. 원격의 독립 UART/FND Top과 Vivado 테스트 설정은 보존해 코어를 아직 그 Top에 통합하지 않았다.
- **검증** — `xvlog` 구문 분석과 `xelab` 정적 elaboration은 통과했다. xsim snapshot 생성은 generated C compile 단계에서 실패해 동작 시뮬레이션 미실행. Basys3 합성·보드 시험도 미실행이다.

## 2026-11-30 · 독립 시험 Top 통합 테스트벤치

- **담당·근거** — 이세형 FPGA 작업, `top_tb.sv`, 기존 `event_uart_pipeline_tb.sv`
- **문제** — 보드 입력·A/B 생성·응답 계측 RTL이 없는 상태에서도 현재 담당 범위인 FND와 이벤트 보존·프레임 조립·USB-UART 연결이 함께 동작하는지 자동 확인할 수단이 필요했습니다.
- **판단과 변경** — 보드용 기본 주파수와 UART 설정은 유지하면서 `top`의 파라미터만 테스트에서 낮출 수 있게 전달했습니다. Vivado 기본 simulation top을 `top_tb`로 등록해 SW 상태 표시, BTND의 `E002`, BTNU 한 건의 22바이트 골든 프레임, 연속 입력 overflow와 `E001` 우선순위를 self-checking 방식으로 검사합니다. 추후 담당 모듈을 한곳에서 합칠 수 있도록 별도 `basys3_output_path` 계층을 제거하고 UART 파이프라인과 FND를 `top`에 직접 배치했습니다. 외부 XDC 포트 `clk`는 유지하고 내부 클록은 `w_clk`로 통일했습니다.
- **검증** — Icarus Verilog로 새 통합 테스트와 기존 파이프라인 회귀 테스트를 실행해 각각 `PASS`를 확인했으며, `w_clk` 변경 후 통합 테스트도 다시 `PASS`했습니다. Vivado 2021.2는 `top_tb`를 simulation top으로 인식했으나 기존 `compile.log` 파일 잠금으로 Behavioral Simulation 실행 전 중단됐으므로, 열려 있는 Vivado 세션을 닫은 뒤 GUI에서 재실행해야 합니다. 실물 보드 검증은 미실행입니다.

## 2026-11-30 · FND와 이벤트 USB-UART 출력 경로 통합

- **담당·근거** — 이세형 작성 `fnd_controller.v`, 기존 이벤트 FIFO·프레임 조립·UART RTL, [FPGA 모듈 구조](FPGA_모듈구조.md)
- **문제** — FND 상태 표시와 이벤트 보존·22바이트 프레임·USB-UART 송신이 개별 모듈로 있어 시험 제어 Top에서 함께 사용할 연결점이 필요했습니다.
- **판단과 변경** — 기존 FND 문자와 상태 코드를 유지하고 자리 선택을 100MHz 클록의 1ms enable로 연결했습니다. 새 `basys3_output_path`가 FND와 UART 파이프라인을 함께 인스턴스하고, overflow와 invalid를 FND 오류 표시와 UART `flags[3]`에 반영합니다. Vivado 프로젝트에 통합 모듈을 합성·구현·시뮬레이션 소스로 등록했습니다.
- **검증** — 사용자 요청에 따라 시뮬레이션·합성·실물 검증은 미실행입니다. 빈 자리표시자인 시험 FSM과 이벤트 생성 RTL을 구현한 뒤 최종 Top 포트와 XDC를 연결해야 합니다.

- **독립 시험 Top 연결** — 다른 담당 모듈 없이 BTNU가 고정 INJECT 이벤트를 제출하고 SW0~SW2가 FND 상태를 선택하도록 `top.v`를 정리했습니다. Basys3 XDC에서 스위치 3개와 FND의 `an[3:0]`, `seg[7:0]` 핀을 활성화했습니다. 버튼은 동기화와 상승 에지 검출만 적용했으며 디바운스는 후속 실물 확인 대상으로 남겼습니다. 시뮬레이션·합성·실물 검증은 미실행입니다.

## 2026-11-23 · FPGA 인수인계 자료 정리

- **담당·근거** — FPGA 기획과 [인수인계 안내](README.md#인수인계), [지그 구매 목록](../docs/assets/motor-test-jig-overview-v2.png).
- **문제** — 기존 스펙의 스위치 선택 흐름과 새 자동 시험 요구사항이 다르고, Vivado 프로젝트에는 보드 제약과 포트가 확정되지 않은 초안이 있다.
- **판단과 변경** — 설계 버전과 파형 자료, FND 표시 계획, 지그 구매안 및 Vivado 초안을 한 브랜치에서 인계할 수 있게 정리했다. 자동 실행 순서와 배치 재시작 신호의 미확정 상태를 기록했다.
- **검증** — XPR과 Top·하위 RTL의 현재 상태를 파일에서 확인했다. RTL 시뮬레이션·합성·실물 조립 검증은 미실행이다.

## 2026-11-20 · FND 표시 설계 v1.4

- **담당·근거** — FPGA 설계 항목. [구현 스펙 v1.4](../docs/FPGA_구현_스펙_v1.4.md), [모듈 구조](FPGA_모듈구조.md), [연결도](FPGA_모듈_연결도.svg).
- **문제** — 로컬 Vivado 초안은 FND 컨트롤러를 참조하지만 시험 상태의 표시 형식과 구동 조건은 문서화돼 있지 않았다.
- **판단과 변경** — 시나리오·phase·READY·DIAG의 4자리 표시와 FPGA 무효·중단 표시를 정했다. v1.4는 FND를 독립 출력 블록으로 연결하고 Basys3 핀 매핑과 검증 항목을 명시한다. FND 신호의 공급 모듈과 포트를 연결도에 표시하고 스펙 Markdown·PDF 본문에 수록했다.
- **검증** — Digilent 문서에서 FND 핀 순서와 active-low 극성을 대조했다. FND RTL 구현, Vivado 시뮬레이션 및 보드 점등 검증은 미실행이다.

## 2026-11-19 · FPGA 모듈 구조와 배선 문서 정리

- **담당·근거** — FPGA 설계 항목. [구현 스펙 v1.3](https://github.com/hckim-dev/can-motor-diagnostics/blob/39debba16dbf5dd8e5482f83874081cbc61afe3b/docs/FPGA_%EA%B5%AC%ED%98%84_%EC%8A%A4%ED%8E%99_v1.3.md), [모듈 구조](FPGA_모듈구조.md), [연결도](FPGA_모듈_연결도.svg).
- **문제** — 전체 처리 흐름과 개별 모듈 도식만으로는 신호의 출발점과 연결 대상을 한눈에 확인하기 어려웠다.
- **판단과 변경** — 기능별 9개 모듈의 입출력과 동작을 기술하고, 공통 신호와 UART 경로의 수락 신호 방향을 연결도에 표시했다.
- **검증** — 문서와 도면의 모듈명, 대기열과 UART 수락 신호의 방향, 스펙의 UART 골든 벡터 CRC 및 GAP_500의 512.5 ms 에지 간격을 대조했다. RTL 시뮬레이션과 실물 계측은 미실행이다.

의미 있는 작업을 마치면 [공통 양식](../docs/development-history.md)에 따라 기록합니다.
