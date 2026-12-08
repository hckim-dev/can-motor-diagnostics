# CAN DO 만능기판 배선 가이드

NUCLEO-F103RB, INA226, CAN 트랜시버를 연결하는 **신호·전원 분배 기판**으로 만능기판을 사용한다. MDD3A는 같은 받침판에 스페이서로 따로 고정하고, 모터 전류가 흐르는 6V 경로는 나사 단자와 절연 전선으로 짧게 연결한다. 5V와 6V의 양극은 각각 별도의 커넥터로 받는다.

## 배치와 전원 경로

아래는 부품면에서 본 배치 예시다. 납땜면에서는 좌우가 반대로 보이므로 작업 전에 각 커넥터의 1번 핀을 양면에 표시한다.

```text
만능기판 · 부품면
 ┌─────────────────────────────────────────────────┐
 │ J1 5V 입력         Nucleo 연결                 │
 │ J5 CAN      J4 트랜시버   J2 I²C     J3 PWM ────┼── MDD3A 제어 입력
 │ CANH/L/GND*                └───────────────┐    │
 └────────────────────────────────────────────┼────┘
                                              │ SDA/SCL/VCC/GND
 6V + → 퓨즈 → 기존 차단 접점 → INA226 션트 → VB+    M1A/M1B → 모터
 6V − ────────────────────────────────────→ VB−
        └─ 짧은 GND 분기 → 논리 GND*
```

- **5V 경로** — 5V 공급기 +를 Nucleo E5V(CN7-6), −를 GND(CN7-8)에 연결한다. MB1136 보드의 외부 E5V 설정은 JP5 2–3, JP1 제거다. 실물 리비전의 실크와 매뉴얼을 대조한다. ST-LINK USB를 함께 쓰면 E5V를 먼저 인가하고 USB를 연결한다. [ST UM1724](https://www.st.com/resource/en/user_manual/dm00105823-stm32-nucleo64-boards-mb1136-stmicroelectronics.pdf)
- **6V 경로** — 공급기 +에서 기존 퓨즈·비상정지 차단 접점을 거쳐 INA226 모듈의 션트 상류로 들어가고, 션트 하류에서 MDD3A VB+로 나간다. 공급기 −는 MDD3A VB−로 직접 돌아간다. 모듈에 INPUT−/OUTPUT−가 있다면 제품 배선도로 두 단자가 공통 리턴인지 확인한다. 모듈에 IN+/IN−만 있다면 두 단자는 션트 양 끝이다. **이 경우 IN−는 6V 음극이 아니라 VB+로 가는 션트 하류다.** [TI INA226 데이터시트](https://www.ti.com/lit/ds/symlink/ina226.pdf)
- **GND 분기** — 공급기 두 대의 출력 절연 및 보호접지 결선, USB를 통한 접지 경로를 확인한 뒤 공통 접지를 허용하는 구성에서 6V 음극 분배점과 논리 GND를 연결한다. 6V 리턴을 Nucleo 헤더나 만능기판 신호 패드에 직렬로 통과시키지 않는다. 5V+와 6V+는 물리적으로 떨어뜨려 둔다.
- **기구 고정** — INA226의 션트 단자와 MDD3A 전력 단자는 드라이버 근처에 고정한다. 6V·모터선은 예상 기동·스톨 전류와 퓨즈에 맞춰 단자·전선·션트 정격을 선정한다. 만능기판의 개별 패드를 납땜으로 이어 전력선을 만들지 않는다. 전원선과 모터선은 당김 방지 클램프로 고정한다.

## 커넥터별 결선표

### 18×29홀 만능기판 배치

![18×29홀 만능기판 부품면과 커넥터별 홀 좌표](assets/perfboard-18x29.svg)

29홀 방향을 가로로 둔다. **부품면**에서 왼쪽 위가 A1이고, 열은 왼쪽에서 오른쪽으로 1~29, 행은 위에서 아래로 A~R이다. 아래 좌표는 **독립 패드형 기판과 2.54mm 간격의 하네스용 핀 헤더** 기준이다. Nucleo·INA226·트랜시버·MDD3A는 하네스로 연결한다. 모듈을 기판에 직접 고정할 때는 실물 치수와 커넥터 피치를 먼저 맞춰 본다.

```text
             왼쪽 · CAN          중앙 · Nucleo             오른쪽 · I²C / PWM
 A~C        장착 여유           장착 여유                  장착 여유
 D          J5 CAN 버스         J1 5V 입력
 H          J4 트랜시버          MCU 전원 헤더             J2 INA226
 K                               MCU 신호 헤더
 N                                                         J3 MDD3A 제어
 Q                               논리 GND 분배점
 R          장착 여유                                      장착 여유
```

| 커넥터 | 위치와 핀 순서 |
|---|---|
| J1 · 5V 입력 | D11 = 5V+, D12 = GND |
| MCU 전원 헤더 | H11 = E5V, H12 = GND, H13 = 3V3 |
| MCU 신호 헤더 | K10 = CAN_TX, K11 = CAN_RX, K12 = SCL, K13 = SDA, K14 = PWM_A, K15 = PWM_B |
| J4 · WCMCU-230 하네스 | H3 = 3V3, H4 = GND, H5 = CTX, H6 = CRX, H7 = CANH, H8 = CANL |
| J5 · USB-CAN 방향 | D3 = CANH, D4 = CANL, D5 = CAN_GND(필요 시) |
| J2 · INA226 논리 하네스 | H21 = VCC, H22 = GND, H23 = SCL, H24 = SDA |
| J3 · MDD3A 제어 하네스 | N22 = PWM_A, N23 = PWM_B, N24 = GND |
| 논리 GND 분배 | Q12 = 논리 GND, Q13 = 6V 음극 분기용 접점(공통 접지가 가능한 구성에서만 사용) |

**납땜면 연결표**의 좌표는 부품면 이름을 그대로 쓴다. 기판을 좌우로 뒤집으면 A1이 오른쪽 위로 가므로, 커넥터의 첫 핀을 양면에 표시한 뒤 연결한다. 신호선이 교차하는 곳에는 절연 전선을 쓴다.

| 네트 | 연결할 홀 |
|---|---|
| 5V 입력 → E5V | D11 ↔ H11 |
| INA226 논리 전원 | H13 ↔ H21 |
| 논리 GND | D12, H12, H4, H22, N24를 Q12 공통점에 연결 |
| CAN TXD / RXD | K10 ↔ H5 / K11 ↔ H6 |
| CANH / CANL | H7 ↔ D3 / H8 ↔ D4, 두 선을 함께 짧게 배선 |
| I²C SCL / SDA | K12 ↔ H23 / K13 ↔ H24 |
| PWM A / B | K14 ↔ N22 / K15 ↔ N23 |
| 조건부 GND | 공통 접지 허용 시 Q12 ↔ Q13을 잇고 Q13에서 6V 음극 분배점으로 연결. USB-CAN 버스 기준선이 필요한 경우 D5 ↔ Q12 |
| WCMCU-230 전원 | H3 ↔ H13(3.3V). D11(5V)과 연결하지 않음 |

J4의 H3~H8은 사용자가 확인한 실물 순서인 **3V3 → GND → CTX → CRX → CANH → CANL**에 맞췄다. 하네스를 연결할 때 각 핀의 실크를 대조한다. 직접 장착하려면 실물 헤더의 피치와 배치도 대조한다. [TI SN65HVD230 데이터시트](https://www.ti.com/lit/ds/symlink/sn65hvd230.pdf)

J5에서 USB-CAN까지 CANH/L은 트위스트 페어로 묶고 왼쪽으로 뺀다. INA226 션트·6V 단자·MDD3A·모터 연결은 기판 오른쪽 바깥에 배치한다. J3의 GND는 제어 신호 기준이며, 6V 전류의 직접 리턴은 공급기 음극과 MDD3A VB− 사이 전선이다. CAN 종단은 모듈과 USB-CAN의 기존 구성부터 확인한다. 커넥터를 끼우기 전에 연결표의 각 쌍에 연속성이 있고 인접 패드끼리 단락이 없는지 멀티미터로 확인한다.

### NUCLEO-F103RB 현재 펌웨어 핀 배정

아래 표와 배치도는 [현재 `motor_mcu.ioc`](../firmware/motor-stm32/motor_mcu.ioc)의 **TIM2 엔코더, TIM3 PWM, I2C1** 설정을 기준으로 한다. 핀 번호는 NUCLEO-F103RB의 **Morpho 커넥터 번호**다. 사용 중인 보드와 펌웨어 빌드를 조립 전에 대조한다. [ST UM1724 표 27](https://www.st.com/resource/en/user_manual/um1724-.pdf#page=57)

| 기능 | Nucleo 핀 | 연결할 상대 단자 |
|---|---|---|
| 5V 입력 | E5V · CN7-6 | 5V 공급기 + |
| 공통 기준 | GND · CN7-8 | 논리 GND 분배점 |
| INA226 전원 | 3V3 · CN7-16 | 3.3V 공급을 지원하는 INA226 모듈의 VCC |
| INA226 SCL | PB6 · CN10-17 | SCL |
| INA226 SDA | PB7 · CN7-21 | SDA |
| 모터 PWM A | PA6 · CN10-13 | MDD3A 제어 헤더 M1A |
| 모터 PWM B | PA7 · CN10-15 | MDD3A 제어 헤더 M1B |
| CAN 송신 | PA12 · CN10-12 | CAN 트랜시버 TXD |
| CAN 수신 | PA11 · CN10-14 | CAN 트랜시버 RXD |
| 엔코더 A / B | PA0 · CN7-28 / PA1 · CN7-30 | REAL/TEST MUX의 A/B 출력 |
| MODE 입력 | PC2 · CN7-35 | REAL/TEST 선택 신호. LOW는 REAL, HIGH는 TEST |
| TEST_READY 출력 | PC0 · CN7-38 | Basys3 JB1 |
| DIAG_FAULT 출력 | PC1 · CN7-36 | Basys3 JB2 |

MODE·TEST_READY·DIAG_FAULT의 현물 연결은 확인 대기다. CN7-36과 CN7-38은 보드 솔더 브리지 구성에 따라 각각 PB9와 PB8로 연결될 수 있으므로, 실제 보드에서 PC1·PC0 연결을 확인한다. [STM32 현물 확인 항목](../firmware/motor-stm32/README.md) · [ST UM1724 표 27](https://www.st.com/resource/en/user_manual/um1724-.pdf#page=57)

### 모듈과 전력 단자

| 커넥터 예시 | 출발 → 도착 | 작업 전 확인 |
|---|---|---|
| J1 · 5V 2핀 | 5V+/− → E5V/GND | 6V 커넥터와 다른 키 또는 명확한 표시 |
| J2 · I²C 4핀 | Nucleo의 3V3/GND/SDA/SCL → INA226 논리 VCC/GND/SDA/SCL | 모듈이 3.3V 공급을 지원하고 SDA/SCL 풀업이 3.3V에 연결되는지 확인. 6V 션트 경로와 논리 VCC는 분리 |
| J3 · PWM 3핀 | Nucleo PWM_A/PWM_B/GND → MDD3A **제어 헤더** M1A/M1B/GND | 펌웨어 핀 대조. MDD3A의 5V0은 출력이므로 외부 5V와 연결하지 않음 |
| J4 · WCMCU-230 | Nucleo CAN_TX → CTX, CRX → CAN_RX, 3.3V/GND → 모듈 3V3/GND | 실물 실크와 MCU의 CAN 핀·remap 설정을 확인 |
| J5 · CAN 버스 3핀 | CANH → H, CANL → L, 필요 시 CAN_GND → 버스 측 GND | USB-CAN 모델의 절연 및 GND 단자 역할 확인 |
| J6 · 모터 전력 2핀 | MDD3A **나사 출력 단자** M1A/M1B → FIT0482 모터 전원선 두 가닥 | 제어 헤더와 동일한 실크가 있으므로 단자 위치로 구분. 모터 단자를 GND에 직결하지 않음 |

INA226 모듈의 별도 VBUS 단자가 노출되어 있다면 드라이버 공급 전압을 읽도록 데이터시트와 모듈 회로도를 대조해 션트 하류(VB+)에 연결한다. 내부에 이미 연결되어 있으면 연결 위치를 확인해 기록한다. PWM이 걸린 모터 출력 대신 VB+에서 공급 전압을 측정하며, 션트로 읽는 전류는 드라이버 공급 경로의 전류다. [TI INA226 데이터시트](https://www.ti.com/lit/ds/symlink/ina226.pdf)

MDD3A는 두 PWM 입력으로 한 채널을 제어한다. 기존 제어 펌웨어에 맞춰 두 입력을 배선하고, 첫 구동 전 리셋·정지에서 양쪽 입력이 LOW인지 확인한다. 엔코더 전원·GND·A/B는 기존 커넥터와 REAL/TEST 선택 경로를 유지하고 모터 두 가닥과 따로 묶는다. INA226 I²C와 CAN은 실제 설정 핀을 확인한 뒤 납땜한다. [Cytron MDD3A 연결 가이드](https://www.cytron.io/tutorial/getting-started-mdd3a-makerdrive-motor-driver-using-arduino) · [DFRobot FIT0482 사양](https://www.dfrobot.com/product-1432.html) · [기존 REAL/TEST 시험 구성](FPGA_구현_스펙_v1.4.md)

CANH/CANL은 트위스트 페어로 기판 가장자리에서 빼고, 모터선 두 가닥도 꼬아서 다른 쪽 가장자리로 뺀다. 두 노드만 양 끝에 위치하면 트랜시버 쪽과 USB-CAN 쪽에서 각각 120Ω을 활성화한다. 전원을 모두 끈 상태에서 H–L 사이를 재면 두 종단이 병렬이므로 약 60Ω이 기대값이다. 절연형 USB-CAN은 제품이 지정한 버스 측 기준 단자만 사용하고 USB 실드나 Jetson 쪽 접지로 절연을 우회하지 않는다. Jetson은 전용 어댑터를 사용한다.

## 처음 전원을 넣는 순서

1. **전원 분리** — 기판 양면의 핀 번호, 5V/6V 극성, 납땜 브리지와 CAN 종단을 확인한다. 션트의 양 끝은 원래 저저항이다. 션트 상류·하류가 6V 음극에 단락됐는지 별도로 확인한다.
2. **5V만 인가** — 처음에는 PWM 커넥터를 MDD3A에서 분리한다. Nucleo E5V·3.3V와 모듈 전압, INA226 주소 응답과 Jetson CAN 수신을 확인한다. MCU 쪽 PWM 두 선이 리셋·정지 상태에서 LOW인지 확인한다.
3. **모터를 뺀 상태로 6V 인가** — 전류 제한을 설정한 공급기로 VB+–VB−의 극성·전압을 확인한다. 전원을 끄고 PWM 하네스를 연결한 뒤 모터를 분리한 상태로 두 전원을 인가한다. 비상정지 시 VB+ 하강과 PWM LOW를 확인하고, 차단된 드라이버에 PWM을 통해 전원이 유입되지 않는지 확인한다. 전원 재투입 후 새 시작 명령 전까지 PWM은 LOW여야 한다.
4. **전원을 끄고 모터 연결** — 모터·휠을 고정한 뒤 낮은 듀티에서 짧게 구동한다. 방향·RPM·전류 부호를 확인하고 무부하 기동 시 VB+와 5V/3.3V가 유지되는지 살핀다. 정지 시 VB+ 상승이나 공급기 보호 동작이 관찰되면 부하를 늘리기 전에 전원과 드라이버 구성을 점검한다.

납땜 전 실물에서 확정할 항목은 INA226 모듈 단자도·션트 정격, CAN 트랜시버 전원과 로직 레벨, USB-CAN 절연·종단, Nucleo의 PWM·I²C·CAN 핀이다.
