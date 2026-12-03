# CAN DO FPGA 작업 지침

저장소 루트의 [작업 지침](../AGENTS.md)을 따른다. 작업 전에 목적·요구사항 근거·수정 범위·완료 기준을 정하고, [통신 규격](../docs/protocol.md), [FPGA 설계·검증 안내](README.md) 및 실제 RTL을 확인한다. 제안, 구현 완료, 현물 검증 상태는 각각 근거와 함께 기록한다.

## 작업 위치

- [Vivado 프로젝트](can_do_encoder_test/can_do_encoder_test.xpr)의 합성 Top은 `top`이며 기본 시뮬레이션 Top은 `tb_top_integrated`다. 소스와 보드 제약의 활성 목록은 XPR을 기준으로 확인한다.
- RTL과 테스트벤치는 각각 [sources_1](can_do_encoder_test/can_do_encoder_test.srcs/sources_1/)과 [sim_1](can_do_encoder_test/can_do_encoder_test.srcs/sim_1/)에 있다. [개발 기록](HISTORY.md)에 변경과 검증 근거를 남긴다.
- 송수신 형식은 [공통 UART 예제](../tests/fixtures/)와 Jetson 수신기를 함께 대조한다. 핀·포트, 전송 형식, XPR·XDC 변경은 해당 변경이 승인 범위에 포함됐을 때 진행한다.

## 검증

- 변경 범위에 맞춰 시뮬레이션을 실행하고, 명령·도구 버전·기대값·결과를 기록한다. 합성·타이밍과 실물 시험의 실행 여부도 각각 표시한다.
- 단일 에이전트가 설계·구현·검증을 모두 수행하면 그 사실을 기록한다. 별도 검증이 요구되면 검증 대상과 합격 기준을 인계한다.
