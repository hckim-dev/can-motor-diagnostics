# CAN DO 문서 안내

## 구현과 재현

| 문서 | 확인할 내용 |
| --- | --- |
| [시스템 구조](architecture.md) | 조립 사진, 통합 경로와 장치별 역할 |
| [통신 규격](protocol.md) | CAN·TCP·UART 필드와 명령·시험 흐름 |
| [만능기판 배선](perfboard-wiring.md) | 조립 기준, STM32 핀 배정, 전원 차단 조건 |
| [통합 단계와 합격 기준](integration.md) | 시험 준비, 단계별 검증 방법, 실물 확인 대기 항목 |
| [공통 시험 입력](../tests/fixtures/README.md) | 코덱과 목업에서 사용하는 CAN·TCP·UART 합성 예제 |

빌드와 실행 방법은 [STM32](../firmware/motor-stm32/README.md), [FPGA](../fpga/README.md), [Jetson 백엔드](../backend/README.md), [Qt](../qt/README.md)의 README에 있습니다.

## 설계 근거와 개발 기록

| 자료 | 확인할 내용 |
| --- | --- |
| [시스템 설계서 v1.5](CAN_DO_System_Design_v1.5.docx) | 통합 설계 기준과 변경 사항을 정리한 부록 C0 |
| [FPGA 구현 스펙 v1.4](FPGA_구현_스펙_v1.4.md) · [v1.5](FPGA_구현_스펙_v1.5.md) | 시험 파형 그림, UART 이벤트, 로컬 관측과 자동 시험 설계안. 현재 버튼·스위치 조작은 [FPGA README](../fpga/README.md#보드-조작과-연결)를 따릅니다. |
| [문서 개발 기록](HISTORY.md) · [개발 기록 작성법](development-history.md) | 문서 변경 근거와 작업별 검증 기록 양식 |

## 보관 자료

- [프로젝트 산출물](presentation/README.md) · 발표 PDF, NO_EDGE 모의 시험 녹화, 별도 실물 시연과 재현 안내
- [시험 지그 구상도](assets/archive/test-jig-concept.png) · 초기 배치와 구매 계획을 기록한 그림. 현재 조립 사진과 배선은 위 구현 문서에서 확인할 수 있습니다.
