/* Host-side peripheral boundary for the production STM32 CAN task and INA226 driver.
 * Each input line advances one scheduler iteration; TX bytes are unchanged. */
#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "main.h"
#undef __HAL_RCC_CAN1_FORCE_RESET
#undef __HAL_RCC_CAN1_RELEASE_RESET
#define __HAL_RCC_CAN1_FORCE_RESET() ((void)0)
#define __HAL_RCC_CAN1_RELEASE_RESET() ((void)0)
#include "../../firmware/motor-stm32/Core/Src/can_com.c"
#include "../../firmware/motor-stm32/Core/Src/ina226_v_i.c"

// Model the two 5 ms tasks in a deterministic order. Only one runs at a time.
#undef taskENTER_CRITICAL
#undef taskEXIT_CRITICAL
#define taskENTER_CRITICAL() ((void)0)
#define taskEXIT_CRITICAL() ((void)0)
#include "../../firmware/motor-stm32/Core/Src/motor_control.c"

static pthread_mutex_t scheduler = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t wake = PTHREAD_COND_INITIALIZER;
static bool motor_turn;
static TIM_TypeDef pwm_regs;
static TIM_HandleTypeDef pwm = {.Instance = &pwm_regs};
static uint32_t clock_ms;
static unsigned test_mode, supply_mv, sensor_ok, ready_pin, diag_pin, queued;
static unsigned bus_off, drop_state, pressed, rx_error, overrun;
static TIM_TypeDef encoder_regs;
static CAN_TypeDef can_regs;
static CAN_RxHeaderTypeDef headers[3];
static uint8_t payloads[3][8];

static void read_step(void)
{
    unsigned count, frames;
    if (scanf("%u %u %u %u %u %u %u %u %u %u %u", &clock_ms, &test_mode, &count,
              &supply_mv, &sensor_ok, &bus_off, &drop_state, &pressed, &rx_error, &overrun, &frames) != 11)
        _Exit(feof(stdin) ? 0 : 1);
    assert(frames <= 3);
    encoder_regs.CNT = count;
    can_regs.ESR = bus_off ? CAN_ESR_BOFF : 0;
    can_regs.RF0R = overrun ? CAN_RF0R_FOVR0 : 0;
    queued = frames;
    for (unsigned i = 0; i < frames; ++i) {
        unsigned id, byte;
        assert(scanf("%x", &id) == 1);
        headers[i].StdId = id;
        assert(scanf("%u", &byte) == 1 && byte <= 8);
        headers[i].DLC = byte;
        memset(payloads[i], 0, 8);
        for (unsigned j = 0; j < headers[i].DLC; ++j) {
            assert(scanf("%x", &byte) == 1);
            payloads[i][j] = byte;
        }
    }
}

uint32_t HAL_GetTick(void) { return clock_ms; }
osStatus_t osDelay(uint32_t ticks)
{
    assert(ticks == 5);
    motor_turn = true;
    pthread_cond_broadcast(&wake);
    while (motor_turn)
        pthread_cond_wait(&wake, &scheduler);
    if (test_mode)
        assert(!permitAllowed && !localSafe && !pwm_regs.CCR1 && !pwm_regs.CCR2);
    printf("pins %u %u %u %u\n", ready_pin, diag_pin, (unsigned)pwm_regs.CCR1, (unsigned)pwm_regs.CCR2);
    fflush(stdout);
    read_step();
    return osOK;
}
GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef *port, uint16_t pin)
{
    (void)port;
    return pin == MODE_Pin ? test_mode : !pressed;
}
void HAL_GPIO_WritePin(GPIO_TypeDef *port, uint16_t pin, GPIO_PinState value)
{
    (void)port;
    if (pin == TEST_READY_Pin) {
        if (ready_pin && !value && (bus_off || overrun || rx_error))
            assert(diag_pin);
        ready_pin = value;
    }
    if (pin == DIAG_FAULT_Pin) diag_pin = value;
}
HAL_StatusTypeDef HAL_CAN_AddTxMessage(CAN_HandleTypeDef *h, const CAN_TxHeaderTypeDef *hdr,
                                      const uint8_t *bytes, uint32_t *mailbox)
{
    if (drop_state && hdr->StdId == MOTOR_STATE) return HAL_ERROR;
    *mailbox = CAN_TX_MAILBOX0;
    h->Instance->TSR = CAN_TSR_TXOK0;
    printf("can %03x ", (unsigned)hdr->StdId);
    for (unsigned j = 0; j < 8; ++j) printf("%02x", bytes[j]);
    puts("");
    return HAL_OK;
}
uint32_t HAL_CAN_IsTxMessagePending(const CAN_HandleTypeDef *h, uint32_t m) { return 0; }
HAL_StatusTypeDef HAL_CAN_AbortTxRequest(CAN_HandleTypeDef *h, uint32_t m) { return HAL_OK; }
HAL_StatusTypeDef HAL_CAN_ConfigFilter(CAN_HandleTypeDef *h, const CAN_FilterTypeDef *f) { return HAL_OK; }
HAL_StatusTypeDef HAL_CAN_Start(CAN_HandleTypeDef *h) { return HAL_OK; }
HAL_StatusTypeDef HAL_CAN_Init(CAN_HandleTypeDef *h) { return HAL_OK; }
HAL_StatusTypeDef HAL_CAN_DeInit(CAN_HandleTypeDef *h) { return HAL_OK; }
uint32_t HAL_CAN_GetRxFifoFillLevel(const CAN_HandleTypeDef *h, uint32_t fifo) { return queued; }
HAL_StatusTypeDef HAL_CAN_GetRxMessage(CAN_HandleTypeDef *h, uint32_t fifo, CAN_RxHeaderTypeDef *hdr, uint8_t *data)
{
    assert(queued);
    if (rx_error) return HAL_ERROR;
    *hdr = headers[0];
    memcpy(data, payloads[0], 8);
    --queued;
    memmove(headers, headers + 1, queued * sizeof(*headers));
    memmove(payloads, payloads + 1, queued * sizeof(*payloads));
    return HAL_OK;
}
HAL_StatusTypeDef HAL_TIM_Encoder_Start(TIM_HandleTypeDef *h, uint32_t ch) { return HAL_OK; }
HAL_StatusTypeDef HAL_I2C_IsDeviceReady(I2C_HandleTypeDef *h, uint16_t addr, uint32_t trials, uint32_t timeout)
{ return sensor_ok ? HAL_OK : HAL_ERROR; }
HAL_StatusTypeDef HAL_I2C_Mem_Write(I2C_HandleTypeDef *h, uint16_t addr, uint16_t reg, uint16_t width,
                                    uint8_t *data, uint16_t size, uint32_t timeout) { return HAL_OK; }
HAL_StatusTypeDef HAL_I2C_Mem_Read(I2C_HandleTypeDef *h, uint16_t addr, uint16_t reg, uint16_t width,
                                   uint8_t *data, uint16_t size, uint32_t timeout)
{
    unsigned value = reg == INA226_REG_MANUFACTURER ? INA226_MANUFACTURER_ID :
                     reg == INA226_REG_CONFIG ? INA226_CONFIG_CONTINUOUS :
                     reg == INA226_REG_BUS_VOLTAGE ? supply_mv * 4 / 5 : 0;
    data[0] = value >> 8;
    data[1] = value;
    return sensor_ok ? HAL_OK : HAL_ERROR;
}
void Error_Handler(void) { abort(); }
HAL_StatusTypeDef HAL_TIM_PWM_Start(TIM_HandleTypeDef *h, uint32_t channel) { return HAL_OK; }
static void *run_motor(void *arg)
{
    pthread_mutex_lock(&scheduler);
    while (!motor_turn)
        pthread_cond_wait(&wake, &scheduler);
    motorTask(arg);
    return NULL;
}
BaseType_t xTaskCreate(TaskFunction_t task, const char *name, configSTACK_DEPTH_TYPE depth,
                       void *arg, UBaseType_t priority, TaskHandle_t *handle)
{
    static pthread_t thread;
    assert(task == motorTask);
    return pthread_create(&thread, NULL, run_motor, arg) == 0 ? pdPASS : pdFAIL;
}
void vTaskDelay(TickType_t delay)
{
    assert(delay == pdMS_TO_TICKS(5U));
    motor_turn = false;
    pthread_cond_broadcast(&wake);
    while (!motor_turn)
        pthread_cond_wait(&wake, &scheduler);
}
UBaseType_t uxTaskGetStackHighWaterMark(TaskHandle_t task) { return 0; }
size_t xPortGetMinimumEverFreeHeapSize(void) { return 0; }
int main(void)
{
    CAN_HandleTypeDef can = {.Instance = &can_regs};
    TIM_HandleTypeDef encoder = {.Instance = &encoder_regs};
    I2C_HandleTypeDef sensor = {0};
    pthread_mutex_lock(&scheduler);
    pwm_regs.ARR = 999;
    main_MotorControl(&pwm);
    read_step();
    CAN_Com_Run(&can, &sensor, &encoder, 1);
    return 1;
}
