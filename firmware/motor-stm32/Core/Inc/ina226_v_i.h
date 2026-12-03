#ifndef INA226_V_I_H
#define INA226_V_I_H

#include <stdbool.h>
#include <stdint.h>
#include "main.h"

#define INA226_CURRENT_VALID  (1U << 0)
#define INA226_VOLTAGE_VALID  (1U << 1)

typedef struct
{
    int16_t current_ma;
    uint16_t bus_mv;
    uint8_t valid_flags;
    uint8_t age_10ms;
} INA226_Measurement;

/* Kept visible for CubeIDE Expressions while the hardware is connected. */
extern volatile uint8_t ina226_status;
extern volatile uint16_t ina226_id;
extern volatile uint32_t ina226_error_count;

bool INA226_Init(I2C_HandleTypeDef *i2c);
bool INA226_Sample(uint32_t now_ms);
void INA226_GetMeasurement(uint32_t now_ms, INA226_Measurement *measurement);

#endif
