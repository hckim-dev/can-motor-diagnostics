# CAN DO 2장 만능기판 배선 가이드

![18×29홀 만능기판 2장과 하네스 연결도](assets/perfboard-18x29.svg)

첨부 배치와 같은 **18×29홀, 2.54 mm 독립 패드 기판 2장** 기준이다. 부품면에서 각 기판의 왼쪽 위가 A1이다. 예를 들어 `2/F19`는 **2번 기판 F행 19열**이다. 납땜면에서는 좌우가 반전된다. 전원을 빼고 두 기판의 A1과 J6 1번을 양면에 표시한 뒤 작업한다.

| 기판 | 기판에 납땜하는 부품 | 연결하는 장치 |
|---|---|---|
| **1번 · 전원·MCU·CAN** | WCMCU-230 6핀 헤더, 5V/CAN/Nucleo 하네스 단자, J6A, C2, CAN 기준선 점퍼 | NUCLEO-F103RB, WCMCU-230, 절연 USB-CAN, 제어 5V 공급기 |
| **2번 · 엔코더·시험·구동 인터페이스** | SN74HC157N 또는 DIP 소켓, BOB-12009 헤더, R1~R13, C1, D1 및 하네스 단자 | Basys3, FIT0482, U200, MDD3A, REAL/TEST, 비상정지, 재투입 버튼, G2R-2 릴레이 |

Nucleo·Basys3·Jetson과 케이스형 U200, MDD3A, 스위치·모터는 받침판/패널에 고정하고 기판의 납땜된 단자에 연결한다. 모터 6V 전류는 퓨즈·릴레이·U200·드라이버의 전용 배선으로 흐른다. PCB형 G2R-2의 비정규 간격 단자는 실제 단자도에 맞는 어댑터에 납땜해 고정한다. WCMCU-230은 기존에 확인한 실크 순서 기준이며 바디 간섭 시 핀명대로 짧은 하네스를 쓴다.

## 1. J6 기판 간 13선 하네스

왼쪽이 1번 핀이다. `J6A`와 `J6B`는 같은 핀 번호끼리 1:1로 잇는다. 13핀 키 커넥터가 없으면 7핀과 6핀으로 나누되 번호를 연속 표기한다. 두 기판의 5V와 3.3V는 J6로 전달되므로 2번 기판 외부 장치의 전원 출력은 역으로 연결하지 않는다.

| J6 핀 | 1번 기판 J6A | 2번 기판 J6B | 신호 |
|---|---|---|---|
| 1 | N16 | B3 | `5V_CTRL` |
| 2 | N17 | B4 | `3V3` |
| 3 | N18 | B5 | `GND` |
| 4 | N19 | B6 | `SCL` |
| 5 | N20 | B7 | `SDA` |
| 6 | N21 | B8 | `PWM_A` |
| 7 | N22 | B9 | `PWM_B` |
| 8 | N23 | B10 | `ENC_A` |
| 9 | N24 | B11 | `ENC_B` |
| 10 | N25 | B12 | `MODE` |
| 11 | N26 | B13 | `ESTOP` |
| 12 | N27 | B14 | `READY` |
| 13 | N28 | B15 | `DIAG` |

## 2. 납땜 부품과 커넥터 좌표

표의 위치는 모두 **해당 기판 내부 좌표**다. 두 단자 부품은 표의 두 홀에 리드를 납땜한다. 단자 간격이 다르면 리드에 절연 튜브를 씌우고 실물 피치에 맞춰 연결한다.

### 1번 기판

| 기호 | 부품 | 홀 또는 범위 | 핀 순서 / 극성 |
|---|---|---|---|
| J1 | 5V 입력 | D11 · D12 | 5V+, GND |
| J4 | WCMCU-230 | H3~H8 | 3V3, GND, CTX, CRX, CANH, CANL |
| J5 | USB-CAN | D3 · D4 · D5 | CANH, CANL, CAN 기준선 |
| JP1 | Nucleo 전원 | H11 · H12 · H13 | E5V, GND, Nucleo 3V3 출력 |
| JP2 | Nucleo 신호 | K10~K21 | CAN_TX, CAN_RX, SCL, SDA, PWM_A, PWM_B, ENC_A, ENC_B, MODE, ESTOP, READY, DIAG |
| J6A | 기판 2로 가는 13선 | N16~N28 | J6 하네스 표의 1~13번 |
| TP1 | 논리 GND 분기 | Q12 | 논리 GND |
| C2 | 470 µF · 5V 레일 | P5 · P7 | P5가 +, P7이 −. 470 µF, 5V보다 높은 정격 |
| JP3 | CAN 기준선 점퍼 | Q3 · Q4 | 필요 시 절연 USB-CAN의 버스 측 GND 연결 |

### 2번 기판

| 기호 | 부품 | 홀 또는 범위 | 핀 순서 / 극성 |
|---|---|---|---|
| J6B | 기판 1에서 오는 13선 | B3~B15 | J6 하네스 표의 1~13번 |
| J8 | Basys3 | B24~B28 | JA1, JA2, JB1, JB2, JA5(GND) |
| U1 | SN74HC157N  /  홈 ← | C16~C23, F16~F23 | F16~F23 = 1~8번, C23~C16 = 9~16번. 홈 왼쪽 |
| U2 | BOB-12009  /  HV 위 | F3~F8, J3~J8 | F3~F8 = HV1 / HV2 / HV / GND / HV3 / HV4. J3~J8 = LV1 / LV2 / LV / GND / LV3 / LV4 |
| J7 | FIT0482 엔코더 | N3~N6 | 엔코더 5V, GND, A, B |
| J2 | U200 HOST | N9~N12 | HOST_5V, HOST_GND, SCL, SDA |
| J9 | 모드·비상정지 상태 | N25 · N26 · N27 | MODE 접점 신호, ESTOP NC2 상태, GND |
| J10 | 차단·재투입 코일 제어 | Q3~Q7 | 5V, NC1 통과, SAFE5, 코일+, 논리 GND |
| J3 | MDD3A 제어 | Q16~Q20 | M1A, M1B, GND, M2A(GND), M2B(GND) |
| TP2 | GND 분기 | G23 | MUX·FPGA GND 분기 |
| C1 | 100 nF | C14 · D14 | 3V3, GND |
| D1 | 1N4007 | P10 · P14 | P10이 띠(캐소드, 코일+), P14가 애노드(GND) |
| R1 | 1 kΩ | H16 · K16 | LV_A, REAL_A |
| R2 | 1 kΩ | H18 · K18 | LV_B, REAL_B |
| R3 | 1 kΩ | H20 · K20 | FPGA_A, TEST_A |
| R4 | 1 kΩ | H22 · K22 | FPGA_B, TEST_B |
| R5 | 10 kΩ | I24 · L24 | TEST_A, GND |
| R6 | 10 kΩ | I26 · L26 | TEST_B, GND |
| R7 | 10 kΩ | I28 · L28 | MODE, 3V3 |
| R8 | 1 kΩ | H11 · K11 | 5V_CTRL, MODE_5V |
| R9 | 1 kΩ | H13 · K13 | 5V_CTRL, ESTOP_5V |
| R10 | 1 kΩ | M16 · M19 | PWM_A, M1A |
| R11 | 1 kΩ | M21 · M24 | PWM_B, M1B |
| R12 | 10 kΩ | O16 · O19 | M1A, GND |
| R13 | 10 kΩ | O21 · O24 | M1B, GND |

SN74HC157N의 F16은 1번 `SEL`이다. F17/F20에 실제 A/B, F18/F21에 FPGA A/B를 연결한다. **F19(4번) → J6 핀 8 → PB6**, **F22(7번) → J6 핀 9 → PB7**이다. F23(8번)과 C17(15번 `/G`)은 GND, C16(16번)은 3.3V다. C1을 U1 옆에 붙이고 C14–C16 및 D14–F23 배선을 짧게 한다. [TI SN74HC157 데이터시트](https://www.ti.com/lit/ds/symlink/sn74hc157.pdf)

BOB-12009의 핀 행 간격은 10.16 mm다. F행을 HV, J행을 LV로 향하게 놓는다. HV에는 5V, LV에는 3.3V를 공급한다. 부품 실크가 다른 호환품은 실크 이름별로 배선한다. [SparkFun 보드 원본](https://github.com/sparkfun/Logic_Level_Bidirectional/tree/master/Hardware)

## 3. 납땜면 점퍼선

**각 줄의 ↔ 한 쌍마다 절연 점퍼선 한 가닥을 납땜한다.** 표의 좌표는 부품면 기준이다. 같은 전원·GND 행 안의 여러 점퍼는 한 네트를 이룬다. 그림에서 점퍼가 가로지르는 다른 홀에는 해당 선을 납땜하지 않는다. R·C·D 양단은 **2절에 적힌 부품**으로 연결한다.

### 1번 기판

| 네트 | 납땜할 홀 쌍 |
|---|---|
| `5V_CTRL` | D11 ↔ H11 · H11 ↔ N16 · N16 ↔ P5 |
| `GND` | D12 ↔ H12 · H12 ↔ Q12 · Q12 ↔ N18 · H12 ↔ H4 · Q12 ↔ P7 · P7 ↔ Q4 |
| `3V3` | H3 ↔ H13 · H13 ↔ N17 |
| `CAN_TX` | H5 ↔ K10 |
| `CAN_RX` | H6 ↔ K11 |
| `CANH` | H7 ↔ D3 |
| `CANL` | H8 ↔ D4 |
| `CAN_REF` | D5 ↔ Q3 |
| `SCL` | K12 ↔ N19 |
| `SDA` | K13 ↔ N20 |
| `PWM_A` | K14 ↔ N21 |
| `PWM_B` | K15 ↔ N22 |
| `ENC_A` | K16 ↔ N23 |
| `ENC_B` | K17 ↔ N24 |
| `MODE` | K18 ↔ N25 |
| `ESTOP` | K19 ↔ N26 |
| `READY` | K20 ↔ N27 |
| `DIAG` | K21 ↔ N28 |

### 2번 기판

| 네트 | 납땜할 홀 쌍 |
|---|---|
| `5V_CTRL` | B3 ↔ F5 · F5 ↔ H11 · H11 ↔ H13 · H13 ↔ N9 · N9 ↔ N3 · N3 ↔ Q3 |
| `3V3` | B4 ↔ J5 · J5 ↔ C14 · C14 ↔ C16 · C16 ↔ L28 |
| `GND` | B5 ↔ D14 · D14 ↔ F23 · F23 ↔ C22 · C22 ↔ C21 · C21 ↔ C19 · C19 ↔ C18 · C18 ↔ C17 · F23 ↔ G23 · G23 ↔ B28 · G23 ↔ L24 · L24 ↔ L26 · L26 ↔ N27 · B5 ↔ F6 · F6 ↔ J6 · J6 ↔ N4 · N4 ↔ N10 · N10 ↔ Q18 · Q18 ↔ Q19 · Q19 ↔ Q20 · Q20 ↔ O24 · Q18 ↔ O19 · B5 ↔ Q7 · Q7 ↔ P14 |
| `SCL` | B6 ↔ N11 |
| `SDA` | B7 ↔ N12 |
| `PWM_A` | B8 ↔ M16 |
| `PWM_B` | B9 ↔ M21 |
| `ENC_A` | B10 ↔ F19 |
| `ENC_B` | B11 ↔ F22 |
| `MODE` | B12 ↔ F16 · F16 ↔ J7 · J7 ↔ I28 |
| `ESTOP` | B13 ↔ J8 |
| `READY` | B14 ↔ B26 |
| `DIAG` | B15 ↔ B27 |
| `FPGA_A` | B24 ↔ H20 |
| `FPGA_B` | B25 ↔ H22 |
| `REAL_A` | F17 ↔ K16 |
| `TEST_A` | F18 ↔ K20 · K20 ↔ I24 |
| `REAL_B` | F20 ↔ K18 |
| `TEST_B` | F21 ↔ K22 · K22 ↔ I26 |
| `RAW_A` | F3 ↔ N5 |
| `RAW_B` | F4 ↔ N6 |
| `MODE_5V` | F7 ↔ K11 · K11 ↔ N25 |
| `ESTOP_5V` | F8 ↔ K13 · K13 ↔ N26 |
| `LV_A` | J3 ↔ H16 |
| `LV_B` | J4 ↔ H18 |
| `COIL_PLUS` | Q6 ↔ P10 |
| `M1A` | Q16 ↔ O16 · O16 ↔ M19 |
| `M1B` | Q17 ↔ O21 · O21 ↔ M24 |

- **U1 미사용 핀** — C18·C19·C21·C22는 위 표대로 GND다. 9번 C23 및 12번 C20은 개방한다.
- **조건부 CAN 기준선** — USB-CAN 사양상 필요한 경우에만 1번 기판 JP3의 Q3–Q4에 점퍼를 꽂는다. CANH/L은 한 쌍으로 배선하고 두 끝 노드의 종단 설정을 확인한다. 절연형 USB-CAN의 버스 측 GND 표기를 사용한다.

## 4. 외부 하네스

### 1번 기판 · MCU와 CAN

| 커넥터 | 홀 | 연결 대상 |
|---|---|---|
| J1 | D11 / D12 | 제어 5V 공급기 + / −. 5V 쪽 퓨즈와 역삽입 방지 단자를 사용 |
| JP1 | H11 / H12 / H13 | Nucleo E5V CN7-6 / GND CN7-8 / 3V3 CN7-16 |
| JP2 CAN | K10 / K11 | PA12 CN10-12 / PA11 CN10-14 |
| JP2 I²C | K12 / K13 | PB10 CN10-25 / PB11 CN10-18 |
| JP2 PWM | K14 / K15 | PA8 CN10-23 / PA9 CN10-21 |
| JP2 엔코더 | K16 / K17 | PB6 CN10-17 / PB7 CN7-21 |
| JP2 모드·비상정지 | K18 / K19 | MODE → PC2 CN7-35 / ESTOP → PC3 CN7-37 **후보** |
| JP2 시험 GPIO | K20 / K21 | READY ← PC0 CN7-38 **후보** / DIAG ← PC1 CN7-36 **후보** |
| J4 | H3~H8 | WCMCU-230 실물 순서 3V3, GND, CTX, CRX, CANH, CANL |
| J5 | D3 / D4 / D5 | USB-CAN CANH / CANL / 버스 측 GND(필요 시) |

I²C와 PWM은 기존 만능기판 문서의 배정안이다. 기존 펌웨어의 핀이 다르면 JP2 하네스를 펌웨어 핀에 맞춘다. READY·DIAG는 실물 Nucleo의 CN7-38/36에 PC0/PC1이 나오는지 솔더 브리지와 연속성을 확인한다. ESTOP 후보는 CubeMX 배정이 확정될 때 연결한다. 외부 E5V를 사용할 때 실물 MB1136 보드에서 JP5 E5V 위치 및 JP1 상태를 확인한다. ST-LINK USB를 함께 쓸 때 E5V를 먼저 인가한다. [ST UM1724](https://www.st.com/resource/en/user_manual/dm00105823-stm32-nucleo64-boards-mb1136-stmicroelectronics.pdf)

### 2번 기판 · MUX 입력과 장치

| 커넥터 | 홀 순서 | 상대 단자 |
|---|---|---|
| J7 · 모터 엔코더 | N3, N4, N5, N6 | FIT0482 엔코더 5V, GND, A, B. 실물 커넥터 핀도와 대조 |
| J8 · FPGA | B24, B25, B26, B27, B28 | Basys3 JA1, JA2, JB1, JB2, JA5 GND. JA/JB 전원핀은 비워 둔다 |
| J2 · INA226 HOST | N9, N10, N11, N12 | U200 PORT.A **빨강 5V**, 검정 GND, 흰색 SCL, 노랑 SDA |
| J3 · MDD3A 제어 | Q16, Q17, Q18, Q19, Q20 | **제어 헤더** M1A, M1B, GND, M2A, M2B. 드라이버 5V0 출력은 개방 |
| J9 · 접점 상태 | N25 ↔ N27 / N26 ↔ N27 | REAL 셀렉터의 상태용 접점 / 비상정지 NC2 접점. 둘 다 해당 접점이 닫힐 때 상태 노드를 GND로 당긴다 |

U200의 HOST 전원은 **5V**이며 I²C HOST 쪽 풀업은 내부 3.3V다. U200 센서 측 `PGND`는 모터 전원 음극, HOST GND는 논리 측이다. 실물 모듈이 U200인지 확인하고 커넥터 실크를 따른다. [M5Stack U200 사양 및 회로도](https://docs.m5stack.com/en/unit/Unit_INA226-10A)

Basys3 **J4 Micro-USB ↔ Jetson USB**와 **USB-CAN 어댑터 ↔ Jetson USB**는 각 장치의 USB 케이블로 연결한다. Basys3의 A/B와 READY/DIAG를 옮기는 J8은 별도 하네스다. 근거는 [FPGA 구현 스펙 v1.4 배선표](FPGA_구현_스펙_v1.4.md#2-외부-인터페이스와-배선)다. [Basys3 매뉴얼](https://digilent.com/reference/_media/basys3:%20basys3_rm.pdf)

### 2번 기판 · REAL/TEST, 비상정지 및 재투입

| 부품 | 납땜 단자에 연결 | 동작 |
|---|---|---|
| 비상정지 NC1 | Q3 ↔ Q4 | 정상 상태에서 코일 허가 경로를 통과시키고, 눌리거나 단선되면 개방 |
| REAL/TEST 셀렉터 전원 허가용 접점 | Q4 ↔ Q5 | REAL에서만 닫힌다. J9의 모드 상태용 접점과 전기적으로 분리된 접점을 사용 |
| 청색 재투입 버튼 NO | Q5 ↔ Q6 | 누르면 릴레이 코일을 인가 |
| G2R-2 보조 COM/NO | COM → Q5, NO → Q6 | 청색 버튼과 병렬 자기유지 |
| G2R-2 코일 | 코일+ → Q6, 코일− → Q7 | D1의 띠는 Q6 쪽, 반대쪽은 Q7 쪽. 코일 하네스는 짧게 배선 |
| G2R-2 주 COM/NO | 6V 퓨즈 출력 → COM, NO → U200 `VCC_IN` | 모터 전원선은 별도 절연 배선으로 연결 |

J9의 MODE는 **REAL에서 LOW**, TEST에서 HIGH다. Q5의 SAFE5는 NC1과 REAL 접점이 모두 닫혀야 공급된다. 비상정지·TEST 전환으로 코일 전원이 끊긴 뒤 REAL로 복귀하면 청색 버튼으로 재투입한다. G2R-2 DC5는 제조사 하부 단자도와 무전원 도통으로 코일·COM·NO를 식별한 뒤 연결한다. [Omron G2R PCB 릴레이 데이터시트](https://files.omron.eu/downloads/latest/datasheet/en/k013_g2r_pcb_power_relay_datasheet_en.pdf)

## 5. 기판 밖 6V 전력 하네스

```text
6V+ → 퓨즈 → G2R-2 주 COM/NO → U200 VCC_IN → U200 VCC_OUT → MDD3A VB+
6V− ──────────────────────────┬→ U200 PGND
                              └→ MDD3A VB−/GND
MDD3A 모터 출력 M1A/M1B ─────────→ FIT0482 모터 전원 2선
```

470 µF 보완 콘덴서를 설치할 경우 드라이버 전원 단자 가까이에서 +를 VB+, −를 VB−에 연결한다. MDD3A의 제어 GND와 전력 리턴은 실물 드라이버 내부 도통을 확인한다. 외부 공급기·USB 접지와 중복 경로를 확인하고 추가 접지 브리지의 필요 여부를 판단한다. **모터의 6V 음극 리턴은 공급기에서 드라이버 전력 단자로 직접 배선한다.** 모터 출력 나사 단자와 PWM 제어 헤더는 위치와 실크를 대조한다. [Cytron MDD3A 연결 가이드](https://sg.cytron.io/tutorial/getting-started-mdd3a-makerdrive-motor-driver-using-arduino)

## 6. 조립 확인 순서

1. 전원을 분리한 상태에서 J6 13선이 번호대로 이어지는지, 5V·3V3·GND가 단락되지 않았는지, MUX·C2·D1 방향과 R값을 확인한다.
2. 모터와 6V를 분리한 채 5V만 인가한다. U200 HOST 5V, U1 VCC 3.3V, MODE의 REAL/TEST 전압과 Nucleo의 PWM 초기 LOW를 확인한다.
3. 전류 제한을 걸고 모터를 분리한 채 6V를 인가한다. REAL에서 재투입하면 VB+가 올라가고, TEST 또는 비상정지에서 VB+가 내려가는지 실측한다.
4. 모터 전원 OFF에서 TEST를 실행해 U1 4번·7번과 Nucleo PB6·PB7에 FPGA A/B가 들어가는지 확인한다. REAL·TEST 전환과 READY·DIAG는 배선과 펌웨어를 대조한다.
5. 모터를 고정하고 전원을 끈 상태에서 하네스를 연결한다. 낮은 듀티에서 방향·RPM·전류를 대조한다.
