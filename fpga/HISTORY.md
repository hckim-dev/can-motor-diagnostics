# FPGA 개발 기록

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

- **담당·근거** — FPGA 설계 항목. [구현 스펙 v1.3](../docs/FPGA_구현_스펙_v1.3.md), [모듈 구조](FPGA_모듈구조.md), [연결도](FPGA_모듈_연결도.svg).
- **문제** — 전체 처리 흐름과 개별 모듈 도식만으로는 신호의 출발점과 연결 대상을 한눈에 확인하기 어려웠다.
- **판단과 변경** — 기능별 9개 모듈의 입출력과 동작을 기술하고, 공통 신호와 UART 경로의 수락 신호 방향을 연결도에 표시했다.
- **검증** — 문서와 도면의 모듈명, 대기열과 UART 수락 신호의 방향, 스펙의 UART 골든 벡터 CRC 및 GAP_500의 512.5 ms 에지 간격을 대조했다. RTL 시뮬레이션과 실물 계측은 미실행이다.

의미 있는 작업을 마치면 [공통 양식](../docs/development-history.md)에 따라 기록합니다.
