#include "can_com.h"
#include "cmsis_os.h"
#include "ina226_v_i.h"
#include "motor_control.h"

#define BENCH_COMMAND_ID 0x600U
#define OP_PERMIT_ID 0x080U
#define ELECTRIC_ID 0x211U
#define COMMAND_TIMEOUT_MS 150U
#define PERMIT_TIMEOUT_MS 200U
#define RELEASE_TIME_MS 2000U
#define ELECTRIC_PERIOD_MS 50U
#define SENSOR_RETRY_MS 1000U
#define TX_TIMEOUT_MS 10U
#define PERMIT_READY (1U << 0)
#define PERMIT_STOP (1U << 2)
#define PERMIT_VALID_MASK (PERMIT_READY | PERMIT_STOP)

volatile uint32_t can_rx_error_count;
volatile uint32_t can_tx_error_count;

static void writeU16(uint8_t *data, uint16_t value)
{
    data[0] = (uint8_t)value;
    data[1] = (uint8_t)(value >> 8);
}

static bool sendElectric(CAN_HandleTypeDef *can, uint16_t sequence,
                         const INA226_Measurement *measurement)
{
    bool running;
    uint8_t data[8];
    uint32_t mailbox;
    CAN_TxHeaderTypeDef header = {
        .StdId = ELECTRIC_ID, .IDE = CAN_ID_STD, .RTR = CAN_RTR_DATA, .DLC = 8U
    };

    MotorControl_GetTelemetry(&running, NULL);
    writeU16(&data[0], sequence);
    writeU16(&data[2], (uint16_t)measurement->current_ma);
    writeU16(&data[4], measurement->bus_mv);
    /* Normal motor project operation uses REAL mode (1). */
    data[6] = measurement->valid_flags | (1U << 2) |
              ((running ? 2U : 1U) << 4);
    data[7] = measurement->age_10ms;
    const uint32_t startedAt = HAL_GetTick();
    while (HAL_CAN_GetTxMailboxesFreeLevel(can) == 0U)
    {
        if (HAL_GetTick() - startedAt >= TX_TIMEOUT_MS)
        {
            can_tx_error_count++;
            return false;
        }
    }
    if (HAL_CAN_AddTxMessage(can, &header, data, &mailbox) != HAL_OK)
    {
        can_tx_error_count++;
        return false;
    }
    return true;
}

void CAN_Com_Run(CAN_HandleTypeDef *can, I2C_HandleTypeDef *sensor,
                 TIM_HandleTypeDef *encoder)
{
    CAN_FilterTypeDef filter = {
        .FilterBank = 0U,
        .FilterIdHigh = 0U,
        .FilterMaskIdHigh = 0U,
        .FilterMaskIdLow = 0x06U, /* Match IDE and RTR as well as StdId. */
        .FilterMode = CAN_FILTERMODE_IDMASK,
        .FilterScale = CAN_FILTERSCALE_32BIT,
        .FilterFIFOAssignment = CAN_FILTER_FIFO0,
        .FilterActivation = ENABLE,
        .SlaveStartFilterBank = 14U
    };
    if (HAL_CAN_ConfigFilter(can, &filter) != HAL_OK || HAL_CAN_Start(can) != HAL_OK ||
        HAL_TIM_Encoder_Start(encoder, TIM_CHANNEL_ALL) != HAL_OK)
    {
        Error_Handler();
    }

    uint32_t releasedAt = HAL_GetTick();
    uint32_t lastCommand = releasedAt;
    uint32_t encoderChangedAt = releasedAt;
    uint32_t lastEncoderCount = __HAL_TIM_GET_COUNTER(encoder);
    uint32_t lastSample = releasedAt - ELECTRIC_PERIOD_MS;
    uint32_t lastSensorInit = releasedAt - SENSOR_RETRY_MS;
    uint16_t sampleSequence = 0U;
    uint16_t lastSequence = 0U;
    MotorDirection direction = MOTOR_DIR_NONE;
    bool sensorReady = false;
    bool sensorValid = false;
    bool releaseObserved = false;
    bool armed = false;
    bool driveActive = false;
    bool wasPressed = true;
    bool opPermitReady = false;
    uint32_t lastPermit = releasedAt - PERMIT_TIMEOUT_MS;

    for (;;)
    {
        uint32_t now = HAL_GetTick();
        const bool pressed = HAL_GPIO_ReadPin(B1_GPIO_Port, B1_Pin) == GPIO_PIN_RESET;

        const uint32_t count = __HAL_TIM_GET_COUNTER(encoder);
        if (count != lastEncoderCount)
        {
            lastEncoderCount = count;
            encoderChangedAt = now;
        }

        if (!pressed)
        {
            if (wasPressed)
            {
                releasedAt = now;
            }
            releaseObserved = true;
            armed = false;
            direction = MOTOR_DIR_NONE;
        }
        else if (!wasPressed && releaseObserved && sensorValid &&
                 now - releasedAt >= RELEASE_TIME_MS &&
                 now - encoderChangedAt >= 500U)
        {
            armed = true;
            lastCommand = now;
        }
        wasPressed = pressed;

        if (!sensorValid || now - lastCommand >= COMMAND_TIMEOUT_MS)
        {
            armed = false;
        }

        /* FIFO0 holds at most three frames. Bound work even on a busy bus. */
        for (unsigned i = 0U; i < 3U && HAL_CAN_GetRxFifoFillLevel(can, CAN_RX_FIFO0); ++i)
        {
            CAN_RxHeaderTypeDef header;
            uint8_t data[8];
            if (HAL_CAN_GetRxMessage(can, CAN_RX_FIFO0, &header, data) != HAL_OK)
            {
                can_rx_error_count++;
                armed = false;
                break;
            }
            if (header.IDE != CAN_ID_STD || header.RTR != CAN_RTR_DATA)
            {
                can_rx_error_count++;
                continue;
            }

            if (header.StdId == OP_PERMIT_ID)
            {
                if (header.DLC != 8U || data[7] != 0U ||
                    (data[6] & (uint8_t)~PERMIT_VALID_MASK) != 0U)
                {
                    can_rx_error_count++;
                    continue;
                }
                if ((data[6] & PERMIT_STOP) != 0U ||
                    (data[6] & PERMIT_READY) == 0U)
                {
                    opPermitReady = false;
                    MotorControl_OnPermit(false);
                }
                else
                {
                    opPermitReady = true;
                    lastPermit = now;
                }
                continue;
            }

            if (header.StdId != BENCH_COMMAND_ID || header.DLC != 4U ||
                data[0] != 0xA5U)
            {
                continue;
            }

            const uint16_t sequence = (uint16_t)(data[2] | ((uint16_t)data[3] << 8));
            const uint16_t advance = (uint16_t)(sequence - lastSequence);
            if (data[1] == 0U || data[1] > (uint8_t)MOTOR_DIR_REVERSE ||
                (direction != MOTOR_DIR_NONE && data[1] != (uint8_t)direction))
            {
                armed = false;
            }
            if (armed && (direction == MOTOR_DIR_NONE || (advance != 0U && advance < 0x8000U)))
            {
                direction = (MotorDirection)data[1];
                lastSequence = sequence;
                lastCommand = now;
            }
        }

        if (opPermitReady && now - lastPermit >= PERMIT_TIMEOUT_MS)
        {
            opPermitReady = false;
            MotorControl_OnPermit(false);
        }

        const bool drive = armed && opPermitReady &&
                           direction != MOTOR_DIR_NONE;
        if (drive)
        {
            if (!driveActive)
            {
                MotorControl_UpdateLocalState(true, true);
            }
            MotorControl_OnPermit(true);
            MotorControl_OnDirection(direction);
        }
        else if (driveActive)
        {
            MotorControl_OnPermit(false);
            MotorControl_UpdateLocalState(false, false);
        }
        driveActive = drive;

        if (now - lastSample >= ELECTRIC_PERIOD_MS)
        {
            INA226_Measurement measurement;
            lastSample = now;
            if (!sensorReady && now - lastSensorInit >= SENSOR_RETRY_MS)
            {
                lastSensorInit = now;
                sensorReady = INA226_Init(sensor);
            }
            sensorValid = sensorReady && INA226_Sample(HAL_GetTick());
            if (!sensorValid)
            {
                sensorReady = false;
                if (driveActive)
                {
                    MotorControl_OnPermit(false);
                    MotorControl_UpdateLocalState(false, false);
                    driveActive = false;
                }
                armed = false;
            }

            INA226_GetMeasurement(HAL_GetTick(), &measurement);
            (void)sendElectric(can, sampleSequence++, &measurement);
        }
        osDelay(5U);
    }
}
