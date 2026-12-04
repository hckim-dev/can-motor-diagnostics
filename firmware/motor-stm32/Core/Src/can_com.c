#include "can_com.h"
#include "cmsis_os.h"
#include "FreeRTOS.h"
#include "task.h"
#include "ina226_v_i.h"
#include "motor_control.h"
#include "test_waveform.h"
#include <string.h>

/* Board commissioning values. Supply validity stays clear without measurements. */
#if defined(TEST_SUPPLY_OFF_MV) && defined(TEST_SUPPLY_ON_MV) && defined(TEST_SUPPLY_STABLE_MS)
#if TEST_SUPPLY_OFF_MV < 0 || TEST_SUPPLY_ON_MV <= TEST_SUPPLY_OFF_MV || TEST_SUPPLY_ON_MV > 30000 || TEST_SUPPLY_STABLE_MS <= 0
#error Invalid motor supply thresholds
#endif
#define SUPPLY_CONFIGURED 1
#endif
#ifndef TEST_FORWARD_SIGN
#define TEST_FORWARD_SIGN 0
#endif
#if TEST_FORWARD_SIGN < -1 || TEST_FORWARD_SIGN > 1
#error Invalid encoder sign
#endif

enum
{
    OP_PERMIT = 0x080,
    MOTOR_FAULT = 0x090,
    COMMAND = 0x100,
    RESULT = 0x110,
    MOTOR_STATE = 0x200,
    SPEED = 0x210,
    ELECTRIC = 0x211,
    SAMPLE_TIME = 0x212,
    TEST_CASE_RESULT = 0x213,
    BENCH = 0x600,
    MOTOR_HELLO = 0x700,
    OP_HELLO = 0x701,
    READY = 1,
    STOP_BIT = 4,
    PERMIT_MS = 200,
    DIRECTION_MS = 150,
    STOPPED = 1,
    RUNNING = 2,
    TEST_ARMED = 3,
    TEST_ACTIVE = 4,
    FAULT = 5,
    REAL = 1,
    TEST = 2,
    TRANSITION = 3,
    CMD_START_REAL = 1,
    CMD_STOP = 2,
    CMD_RESET = 3,
    CMD_ARM_TEST = 4,
    OK = 0,
    BAD_EPOCH,
    BAD_SEQUENCE,
    BAD_STATE,
    BAD_MODE,
    INHIBIT,
    BAD_ARGUMENT,
    NOT_CONFIGURED
};

volatile uint32_t can_rx_error_count, can_tx_error_count;
volatile uint32_t can_stack_min_free_bytes, rtos_heap_min_free_bytes;

typedef struct
{
    uint16_t argument;
    uint8_t opcode, detail, state;
} CommandRecord;

typedef struct
{
    uint32_t epoch, operatorBoot, permitAt, directionAt;
    uint16_t aliveSeq, directionSeq, fault;
    uint8_t lastCommand, faultEvent;
    uint8_t mode, candidateMode, testState, supply, candidateSupply;
    uint32_t modeSince, transitionSince, supplySince, armAt, windowAt, edgeAt;
    uint32_t windowCount;
    uint8_t goodWindows;
    bool readyAsserted, operatorAnnounced;
    bool haveAlive, haveDirectionSeq, permitted, armed, driving, statusChanged;
    MotorDirection direction;
    CommandRecord commands[UINT8_MAX];
    WaveRun wave;
    uint8_t stopRequest[8], stopReply[8];
} Control;

static uint16_t read16(const uint8_t *p) { return (uint16_t)(p[0] | ((uint16_t)p[1] << 8)); }
static uint32_t read32(const uint8_t *p) { return read16(p) | ((uint32_t)read16(p + 2) << 16); }
static void put16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}
static void put32(uint8_t *p, uint32_t v)
{
    put16(p, (uint16_t)v);
    put16(p + 2, (uint16_t)(v >> 16));
}

static bool newer(uint16_t seq, uint16_t previous)
{
    uint16_t advance = (uint16_t)(seq - previous);
    return advance != 0U && advance < 0x8000U;
}

/* One sender owns all mailboxes. Complete each frame before the next sample
 * fragment, so the bus cannot reorder fragments by CAN identifier. */
static bool transmit(CAN_HandleTypeDef *can, uint16_t id, uint8_t data[8])
{
    CAN_TxHeaderTypeDef header = {.StdId = id, .IDE = CAN_ID_STD, .RTR = CAN_RTR_DATA, .DLC = 8U};
    uint32_t mailbox;
    if (HAL_CAN_AddTxMessage(can, &header, data, &mailbox) == HAL_OK)
    {
        uint32_t start = HAL_GetTick();
        while (HAL_CAN_IsTxMessagePending(can, mailbox))
        {
            if (HAL_GetTick() - start >= 5U)
            {
                HAL_CAN_AbortTxRequest(can, mailbox);
                ++can_tx_error_count;
                return false;
            }
            osDelay(1U);
        }
        uint32_t ok = mailbox == CAN_TX_MAILBOX0   ? CAN_TSR_TXOK0
                      : mailbox == CAN_TX_MAILBOX1 ? CAN_TSR_TXOK1
                                                   : CAN_TSR_TXOK2;
        if (can->Instance->TSR & ok)
            return true;
    }
    ++can_tx_error_count;
    return false;
}

static uint8_t stateOf(const Control *c)
{
    bool running;
    MotorControl_GetTelemetry(&running, NULL);
    return c->fault ? FAULT : c->testState ? c->testState : running ? RUNNING : STOPPED;
}

static void disarm(Control *c)
{
    MotorControl_OnPermit(false);
    MotorControl_UpdateLocalState(false, false);
    c->armed = false;
    c->driving = false;
    c->direction = MOTOR_DIR_NONE;
}

static void resetControlSession(Control *c)
{
    disarm(c);
    c->testState = 0;
    c->readyAsserted = false;
    HAL_GPIO_WritePin(TEST_READY_GPIO_Port, TEST_READY_Pin, GPIO_PIN_RESET);
    c->permitted = false;
    c->haveAlive = false;
    c->haveDirectionSeq = false;
    c->lastCommand = 0U;
    memset(c->commands, 0, sizeof(c->commands));
    c->statusChanged = true;
    if (c->epoch && (uint16_t)c->epoch != UINT16_MAX)
        ++c->epoch;
    else
        c->epoch = 0U; /* Exhausted or unverified boot counter. */
}

static void renewSession(Control *c)
{
    Wave_Cancel(&c->wave);
    resetControlSession(c);
}

static void latchFault(Control *c, uint16_t mask)
{
    if (!(c->fault & mask)) {
        c->fault |= mask;
        ++c->faultEvent;
        HAL_GPIO_WritePin(DIAG_FAULT_GPIO_Port, DIAG_FAULT_Pin, GPIO_PIN_SET);
        /* Keep only the passive observer alive for the expected injection. */
        if (mask == (1U << 2) && c->mode == TEST && c->testState == TEST_ACTIVE &&
            c->wave.phase == WAVE_GAP)
            resetControlSession(c);
        else
            renewSession(c);
    }
}

static void loseControlLink(Control *c)
{
    if (c->fault & 2U)
        renewSession(c);
    else
        latchFault(c, 2U);
}

static void observeMode(Control *c, uint32_t now)
{
    uint8_t mode = HAL_GPIO_ReadPin(MODE_GPIO_Port, MODE_Pin) ? TEST : REAL;
    if (mode != c->candidateMode) {
        if (c->mode != TRANSITION) {
            c->transitionSince = now;
            if (c->mode)
                renewSession(c);
        }
        c->mode = TRANSITION;
        c->wave = (WaveRun){0}; /* Results belong to this TEST-mode visit. */
        c->candidateMode = mode;
        c->modeSince = now;
    }
    if (c->mode == TRANSITION) {
        if (now - c->modeSince >= 20U) {
            c->mode = mode;
            c->statusChanged = true;
        } else if (now - c->transitionSince >= 500U)
            latchFault(c, 1U << 7);
    }
}

static void observeSupply(Control *c, const INA226_Measurement *m, uint32_t now)
{
    uint8_t previous = c->supply;
    uint8_t candidate = 0;
#ifdef SUPPLY_CONFIGURED
    if (m->valid_flags & INA226_VOLTAGE_VALID) {
        if (m->bus_mv <= TEST_SUPPLY_OFF_MV) candidate = 4U;
        else if (m->bus_mv >= TEST_SUPPLY_ON_MV) candidate = 6U;
    }
#else
    (void)m;
#endif
    if (candidate != c->candidateSupply) {
        c->candidateSupply = candidate;
        c->supplySince = now;
        c->supply = 0;
    }
#ifdef SUPPLY_CONFIGURED
    if (now - c->supplySince >= TEST_SUPPLY_STABLE_MS)
        c->supply = candidate;
#endif
    if (previous != c->supply)
        c->statusChanged = true;
    if ((c->testState || c->wave.phase != WAVE_IDLE) && c->supply != 4U)
        latchFault(c, 1U << 6);
}

static void observeEncoder(Control *c, uint32_t now, int16_t delta)
{
    if (c->mode == TEST && (c->readyAsserted || c->wave.phase == WAVE_GAP ||
                            c->wave.phase == WAVE_RECOVERING)) {
        Wave_Sample(&c->wave, now, (int32_t)delta * TEST_FORWARD_SIGN,
                    c->testState == TEST_ACTIVE);
    }
    if (c->testState == TEST_ARMED) {
        if (now - c->armAt >= 5000U) {
            renewSession(c);
            return;
        }
        if (!c->readyAsserted)
            return;
        int32_t forward = (int32_t)delta * TEST_FORWARD_SIGN;
        if (forward < 0 || now - c->edgeAt >= 100U) {
            c->windowAt = now;
            c->windowCount = c->goodWindows = 0;
        }
        if (forward > 0)
            c->windowCount += (uint16_t)forward;
        if (now - c->windowAt >= 100U) {
            if (c->windowCount >= 6 && c->windowCount <= 10)
                ++c->goodWindows;
            else
                c->goodWindows = 0;
            c->windowAt = now;
            c->windowCount = 0;
            if (c->goodWindows == 5U) {
                c->testState = TEST_ACTIVE;
                c->statusChanged = true;
            }
        }
    } else if (c->testState == TEST_ACTIVE && now - c->edgeAt >= 200U)
        latchFault(c, 1U << 2);
    if (delta)
        c->edgeAt = now;
}

static void expire(Control *c, uint32_t now)
{
    if (c->permitted && now - c->permitAt >= PERMIT_MS)
    {
        loseControlLink(c);
    }
    else if (c->armed && now - c->directionAt >= DIRECTION_MS)
        disarm(c);
}

static void onPermit(Control *c, const uint8_t *p, uint32_t now)
{
    if (!c->epoch || read32(p) != c->epoch || p[7] || (p[6] & ~(READY | STOP_BIT)))
        return;
    if (p[6] & STOP_BIT)
    {
        renewSession(c);
        return;
    }
    uint16_t seq = read16(p + 4);
    if (!c->operatorAnnounced || (c->haveAlive && !newer(seq, c->aliveSeq)))
        return;
    c->aliveSeq = seq;
    c->haveAlive = true;
    if ((p[6] & READY) && (c->mode == REAL || c->mode == TEST))
    {
        c->permitted = true;
        c->permitAt = now;
        MotorControl_OnPermit(c->mode == REAL);
    }
    else if (c->permitted)
        renewSession(c);
}

static void onDirection(Control *c, const uint8_t *p, uint32_t now, bool shaftStopped)
{
    uint8_t dir = p[1];
    if (dir == MOTOR_DIR_NONE || dir > MOTOR_DIR_REVERSE || (c->driving && dir != c->direction))
    {
        disarm(c);
        return;
    }
    if (!c->armed || !c->permitted || c->fault)
        return;
    uint16_t seq = read16(p + 2);
    if (c->haveDirectionSeq && !newer(seq, c->directionSeq))
        return;
    if (!c->driving)
    {
        if (!shaftStopped)
        {
            disarm(c);
            return;
        }
        MotorControl_UpdateLocalState(true, true);
    }
    c->direction = (MotorDirection)dir;
    c->directionSeq = seq;
    c->haveDirectionSeq = true;
    c->directionAt = now;
    c->driving = true;
    MotorControl_OnDirection(c->direction);
}

static void onCommand(Control *c, CAN_HandleTypeDef *can, const uint8_t *p, bool sensorValid,
                      bool released, bool shaftStopped)
{
    uint32_t epoch = read32(p);
    uint8_t seq = p[4], opcode = p[5];
    uint16_t argument = read16(p + 6);
    if (!seq || !(epoch >> 16) || !(uint16_t)epoch)
        return;

    uint8_t reply[8] = {0};
    memcpy(reply, p, 5U);
    uint8_t detail = OK;
    bool save = false;
    CommandRecord *record = &c->commands[seq - 1U];
    bool stop = opcode == CMD_STOP && !argument;
    if (stop && memcmp(p, c->stopRequest, 8U) == 0)
    {
        transmit(can, RESULT, c->stopReply);
        return;
    }
    if (epoch != c->epoch)
        detail = BAD_EPOCH;
    else if (stop)
    {
        if (seq <= c->lastCommand)
            detail = BAD_SEQUENCE;
        renewSession(c); /* Even a stale sequence in this epoch suppresses output. */
    }
    else if (record->state && record->opcode == opcode && record->argument == argument)
    {
        reply[5] = record->detail == OK ? 1U : 2U;
        reply[6] = record->detail;
        reply[7] = record->state;
        transmit(can, RESULT, reply);
        return;
    }
    else if (seq <= c->lastCommand)
        detail = BAD_SEQUENCE;
    else
    {
        c->lastCommand = seq;
        save = true;
        if (opcode < CMD_START_REAL || opcode > CMD_ARM_TEST ||
            (opcode == CMD_START_REAL ? (!argument || argument > INT16_MAX) : argument != 0U))
            detail = BAD_ARGUMENT;
        else if (!c->permitted)
            detail = INHIBIT;
        else if (opcode == CMD_START_REAL)
            detail =
                NOT_CONFIGURED; /* No validated RPM calibration, supply thresholds or NC2 input. */
        else if (opcode == CMD_ARM_TEST) {
            if (c->mode != TEST) detail = BAD_MODE;
            else if (c->fault || c->testState || c->wave.pending) detail = BAD_STATE;
            else if (c->supply != 4U || !sensorValid || !TEST_FORWARD_SIGN) detail = INHIBIT;
            else {
                disarm(c);
                c->testState = TEST_ARMED;
                Wave_Begin(&c->wave, epoch, seq);
                c->armAt = c->windowAt = c->edgeAt = HAL_GetTick();
                c->windowCount = c->goodWindows = 0;
                c->statusChanged = true;
            }
        }
        else if (opcode == CMD_RESET && c->fault && released && sensorValid && shaftStopped &&
                 ((c->mode == REAL && (!(c->fault & (1U << 6)) || c->supply == 6U)) ||
                  (c->mode == TEST && c->supply == 4U)))
        {
            Wave_Cancel(&c->wave);
            c->fault = 0U;
            HAL_GPIO_WritePin(DIAG_FAULT_GPIO_Port, DIAG_FAULT_Pin, GPIO_PIN_RESET);
            ++c->faultEvent;
            c->statusChanged = true;
        }
        else
            detail = BAD_STATE;
    }
    reply[5] = detail == OK ? 1U : 2U;
    reply[6] = detail;
    reply[7] = stateOf(c);
    if (stop && detail != BAD_EPOCH)
    {
        memcpy(c->stopRequest, p, 8U);
        memcpy(c->stopReply, reply, 8U);
    }
    else if (save)
    {
        *record = (CommandRecord){.argument = argument, .opcode = opcode,
                                  .detail = detail, .state = reply[7]};
    }
    transmit(can, RESULT, reply);
}

static void sendStatus(Control *c, CAN_HandleTypeDef *can)
{
    uint8_t data[8] = {0};
    put32(data, c->epoch);
    data[4] = 2;
    data[5] = 1;
    data[6] = 3; /* INA226 and TEST GPIO. */
    bool helloSent = transmit(can, MOTOR_HELLO, data);
    data[4] = stateOf(c);
    data[5] = c->mode;
    data[6] = c->permitted | c->supply | (c->fault ? 8U : 0U) | (c->readyAsserted ? 16U : 0U);
    data[7] = c->lastCommand;
    bool stateSent = transmit(can, MOTOR_STATE, data);
    put16(data + 4, c->fault);
    data[6] = c->faultEvent;
    data[7] = c->mode;
    bool faultSent = transmit(can, MOTOR_FAULT, data);
    if (c->mode == TEST && c->wave.pending) {
        put32(data, c->wave.armEpoch);
        data[4] = c->wave.armSequence;
        data[5] = c->wave.result;
        put16(data + 6, c->wave.gapMs);
        if (transmit(can, TEST_CASE_RESULT, data))
            c->wave.pending = false;
    }
    if (c->testState == TEST_ARMED && !c->readyAsserted && helloSent && stateSent && faultSent) {
        HAL_GPIO_WritePin(TEST_READY_GPIO_Port, TEST_READY_Pin, GPIO_PIN_SET);
        c->readyAsserted = true;
        c->windowAt = c->edgeAt = HAL_GetTick();
        c->statusChanged = true;
    }
}

static void sendSample(Control *c, CAN_HandleTypeDef *can, uint16_t seq, uint32_t when)
{
    INA226_Measurement m;
    uint16_t pwm;
    INA226_GetMeasurement(HAL_GetTick(), &m);
    MotorControl_GetTelemetry(NULL, &pwm);
    uint8_t sampleState = stateOf(c);
    uint8_t data[8];
    put16(data, seq);
    put16(data + 2, (uint16_t)INT16_MIN); /* Uncalibrated encoder. */
    put16(data + 4, UINT16_MAX);          /* No RPM setpoint during bench drive. */
    put16(data + 6, pwm);
    if (!transmit(can, SPEED, data))
        return;
    put16(data + 2, (uint16_t)m.current_ma);
    put16(data + 4, m.bus_mv);
    data[6] = m.valid_flags | (c->mode << 2) | (sampleState << 4);
    data[7] = m.age_10ms;
    if (!transmit(can, ELECTRIC, data))
        return;
    put32(data + 2, when);
    put16(data + 6, (uint16_t)(c->epoch >> 16));
    transmit(can, SAMPLE_TIME, data);
}

void CAN_Com_Run(CAN_HandleTypeDef *can, I2C_HandleTypeDef *sensor, TIM_HandleTypeDef *encoder,
                 uint16_t motorBoot)
{
    /* Four standard data IDs in a single bxCAN 16-bit list bank. */
    CAN_FilterTypeDef filter = {.FilterIdHigh = OP_PERMIT << 5,
                                .FilterIdLow = COMMAND << 5,
                                .FilterMaskIdHigh = OP_HELLO << 5,
                                .FilterMaskIdLow = BENCH << 5,
                                .FilterMode = CAN_FILTERMODE_IDLIST,
                                .FilterScale = CAN_FILTERSCALE_16BIT,
                                .FilterFIFOAssignment = CAN_FILTER_FIFO0,
                                .FilterActivation = ENABLE,
                                .SlaveStartFilterBank = 14U};
    if (HAL_CAN_ConfigFilter(can, &filter) != HAL_OK || HAL_CAN_Start(can) != HAL_OK ||
        HAL_TIM_Encoder_Start(encoder, TIM_CHANNEL_ALL) != HAL_OK)
        Error_Handler();

    static Control c;
    c.epoch = motorBoot ? ((uint32_t)motorBoot << 16) | 1U : 0U;
    uint32_t releasedAt = HAL_GetTick(), encoderChangedAt = releasedAt;
    uint32_t lastCount = __HAL_TIM_GET_COUNTER(encoder);
    uint32_t lastSample = releasedAt - 50U, lastInit = releasedAt - 1000U;
    uint32_t lastStatus = releasedAt - 100U, lastMemory = releasedAt - 1000U;
    bool wasPressed = true, sensorReady = false, sensorValid = false;
    uint16_t sampleSeq = 0;
    bool canRestartPending = false;
    for (;;)
    {
        uint32_t now = HAL_GetTick();
        expire(&c, now); /* Process a missed deadline before accepting fresh frames. */
        observeMode(&c, now);
        if (!canRestartPending && (can->Instance->ESR & CAN_ESR_BOFF)) {
            loseControlLink(&c);
            c.operatorAnnounced = false;
            canRestartPending = true;
        }
        if (canRestartPending) {
            /* Clear old mailboxes and FIFO before a new control session. */
            HAL_CAN_DeInit(can);
            __HAL_RCC_CAN1_FORCE_RESET();
            __HAL_RCC_CAN1_RELEASE_RESET();
            if (HAL_CAN_Init(can) != HAL_OK || HAL_CAN_ConfigFilter(can, &filter) != HAL_OK ||
                HAL_CAN_Start(can) != HAL_OK) {
                osDelay(100U);
                continue;
            }
            canRestartPending = false;
        }
        uint32_t count = __HAL_TIM_GET_COUNTER(encoder);
        observeEncoder(&c, now, (int16_t)(count - lastCount));
        if (count != lastCount)
        {
            encoderChangedAt = now;
            lastCount = count;
        }
        bool shaftStopped = now - encoderChangedAt >= 500U;
        bool pressed = HAL_GPIO_ReadPin(B1_GPIO_Port, B1_Pin) == GPIO_PIN_RESET;
        if (!pressed && wasPressed)
        {
            releasedAt = now;
            if (c.armed || c.driving)
                disarm(&c);
            c.haveDirectionSeq = false; /* Bench sender may restart between button cycles. */
        }
        if (c.mode == REAL && pressed && !wasPressed && c.permitted && !c.fault && sensorValid && shaftStopped &&
            now - releasedAt >= 2000U)
        {
            c.armed = true;
            c.directionAt = now;
        }
        wasPressed = pressed;
        for (unsigned i = 0; ; ++i)
        {
            /* A local stop can occur after the final command has already replied. */
            if (c.lastCommand == UINT8_MAX && !c.driving && !c.testState)
                renewSession(&c);
            if (i == 3U || !HAL_CAN_GetRxFifoFillLevel(can, CAN_RX_FIFO0))
                break;
            CAN_RxHeaderTypeDef header;
            uint8_t data[8];
            if (__HAL_CAN_GET_FLAG(can, CAN_FLAG_FOV0))
            {
                __HAL_CAN_CLEAR_FLAG(can, CAN_FLAG_FOV0);
                ++can_rx_error_count;
                loseControlLink(&c);
                break;
            }
            if (HAL_CAN_GetRxMessage(can, CAN_RX_FIFO0, &header, data) != HAL_OK)
            {
                ++can_rx_error_count;
                loseControlLink(&c);
                break;
            }
            now = HAL_GetTick();
            expire(&c, now);
            if (header.IDE != CAN_ID_STD || header.RTR != CAN_RTR_DATA)
                continue;
            if (header.StdId == OP_HELLO && header.DLC == 8U && data[4] == 2U && data[5] == 1U &&
                !data[6] && !data[7] && read32(data) && read32(data) >= c.operatorBoot)
            {
                if (c.operatorBoot && c.operatorBoot != read32(data))
                    renewSession(&c);
                c.operatorBoot = read32(data);
                c.operatorAnnounced = true;
            }
            else if (header.StdId == OP_PERMIT && header.DLC == 8U)
                onPermit(&c, data, now);
            else if (header.StdId == BENCH && header.DLC == 4U && data[0] == 0xA5U)
                onDirection(&c, data, now, shaftStopped);
            else if (header.StdId == COMMAND && header.DLC == 8U)
                onCommand(&c, can, data, sensorValid, !pressed, shaftStopped);
        }
        now = HAL_GetTick();
        if (now - lastSample >= 50U)
        {
            lastSample = now;
            if (!sensorReady && now - lastInit >= 1000U)
            {
                lastInit = now;
                sensorReady = INA226_Init(sensor);
            }
            sensorValid = sensorReady && INA226_Sample(now);
            if (!sensorValid)
            {
                sensorReady = false;
                latchFault(&c, 1U << 5);
            }
            INA226_Measurement measurement;
            INA226_GetMeasurement(now, &measurement);
            observeSupply(&c, &measurement, now);
            if (c.epoch)
                sendSample(&c, can, sampleSeq++, now);
        }
        if (c.epoch && (now - lastStatus >= 100U || c.statusChanged))
        {
            lastStatus = now;
            c.statusChanged = false;
            sendStatus(&c, can);
        }
        if (now - lastMemory >= 1000U)
        {
            lastMemory = now;
            can_stack_min_free_bytes = uxTaskGetStackHighWaterMark(NULL) * sizeof(StackType_t);
            rtos_heap_min_free_bytes = xPortGetMinimumEverFreeHeapSize();
        }
        osDelay(5U);
    }
}
