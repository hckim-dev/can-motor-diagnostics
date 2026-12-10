# CAN DO 문서 안내

## 발표와 시연

| 자료 | 확인할 내용 |
| --- | --- |
| [발표자료 PDF](presentation/can-do-presentation.pdf) | 24장. 시스템 구조, STM32·FPGA·Jetson·Qt의 구현 사례와 검증 결과. 7장의 시연은 아래 영상으로 확인합니다. |
| NO_EDGE 시연 영상 · [저장소 MP4](presentation/can-do-no-edge-qt-simulation.mp4) · [GitHub 첨부](https://github.com/user-attachments/assets/33e8a880-d946-4dd6-8618-639dbf7e07fb) | 약 21초. 실물 장비 전경에 이어 Qt 모의 시험에서 A/B 전이 중단과 예상 고장에 대한 PASS를 보여줍니다. |
| [Basys3 직결 실물 시연 안내](https://github.com/hckim-dev/can-motor-diagnostics/blob/demo/real-test-switch/fpga/real-test-demo/README.md) | 별도 브랜치. Windows Qt에서 실제 모터 A/B를 관측한 뒤 FPGA가 생성한 NO_EDGE 파형을 재생합니다. |

통합 시스템의 다음 실물 검증은 실제 A/B 주입, DIAG 상승, CAN 고장 보고를 같은 시험 회차로 대조하고 응답시간을 계측하는 일입니다.

## 시스템과 결선

| 문서 | 확인할 내용 |
| --- | --- |
| [시스템 구조](architecture.md) | 장비 전경, 통합 경로와 장치별 역할 |
| [시스템 설계서 v1.5](CAN_DO_System_Design_v1.5.docx) · [통신 규격](protocol.md) | 설계 기준과 부록 C0, 현재 통신 흐름 |
| [통합 단계와 합격 기준](integration.md) · [만능기판 배선](perfboard-wiring.md) | 실물 시험 준비, 현재 STM32 핀, 6V 차단 조건 |
| [FPGA 구현 스펙 v1.4](FPGA_구현_스펙_v1.4.md) · [v1.5](FPGA_구현_스펙_v1.5.md) | 시험 파형과 UART 이벤트, 로컬 관측 및 자동 시험 설계안 |
| [개발 기록 작성법](development-history.md) · [문서 개발 기록](HISTORY.md) | 변경 근거와 검증 기록 관리 |

실행과 빌드는 [STM32](../firmware/motor-stm32/README.md), [FPGA](../fpga/README.md), [백엔드](../backend/README.md), [Qt](../qt/README.md)의 README에서 확인할 수 있습니다.
