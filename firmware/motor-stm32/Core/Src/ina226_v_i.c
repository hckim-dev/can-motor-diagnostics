#include "ina226_v_i.h"

#include <limits.h>

#define INA226_ADDR                  (0x41U << 1)
#define INA226_REG_CONFIG            0x00U
#define INA226_REG_SHUNT_VOLTAGE     0x01U
#define INA226_REG_BUS_VOLTAGE       0x02U
#define INA226_REG_MANUFACTURER      0xFEU
#define INA226_MANUFACTURER_ID       0x5449U

/*
 * M5Stack INA226-1A: 80 mOhm shunt, address 0x41.
 * CONFIG 0x4217 keeps continuous shunt+bus conversion and selects
 * 4 averages, 140 us bus conversion and 332 us shunt conversion.
 */
#define INA226_CONFIG_CONTINUOUS     0x4217U
#define INA226_I2C_TIMEOUT_MS        10U
#define INA226_MAX_BUS_MV            30000U
#define INA226_MAX_ABS_CURRENT_MA    1000
#define INA226_MAX_REPORTED_AGE_MS   2540U

volatile uint8_t ina226_status = HAL_ERROR;
volatile uint16_t ina226_id = 0U;
volatile uint32_t ina226_error_count = 0U;

static I2C_HandleTypeDef *ina226_i2c;
static bool ina226_initialized;
static bool current_available;
static bool voltage_available;
static int16_t latest_current_ma;
static uint16_t latest_bus_mv;
static uint32_t current_measured_at_ms;
static uint32_t voltage_measured_at_ms;

static HAL_StatusTypeDef readRegister(uint8_t reg, uint16_t *value)
{
    uint8_t data[2];
    HAL_StatusTypeDef status;

    if (ina226_i2c == NULL || value == NULL)
    {
        return HAL_ERROR;
    }

    status = HAL_I2C_Mem_Read(ina226_i2c, INA226_ADDR, reg,
                              I2C_MEMADD_SIZE_8BIT, data, sizeof(data),
                              INA226_I2C_TIMEOUT_MS);
    if (status == HAL_OK)
    {
        *value = ((uint16_t)data[0] << 8) | data[1];
    }

    return status;
}

static HAL_StatusTypeDef writeRegister(uint8_t reg, uint16_t value)
{
    uint8_t data[2] = {(uint8_t)(value >> 8), (uint8_t)value};

    if (ina226_i2c == NULL)
    {
        return HAL_ERROR;
    }

    return HAL_I2C_Mem_Write(ina226_i2c, INA226_ADDR, reg,
                             I2C_MEMADD_SIZE_8BIT, data, sizeof(data),
                             INA226_I2C_TIMEOUT_MS);
}

bool INA226_Init(I2C_HandleTypeDef *i2c)
{
    uint16_t manufacturer = 0U;
    uint16_t config = 0U;

    ina226_i2c = i2c;
    ina226_initialized = false;
    ina226_id = 0U;

    if (i2c == NULL)
    {
        ina226_status = HAL_ERROR;
        ina226_error_count++;
        return false;
    }

    ina226_status = HAL_I2C_IsDeviceReady(i2c, INA226_ADDR, 3U,
                                           INA226_I2C_TIMEOUT_MS);
    if (ina226_status == HAL_OK)
    {
        ina226_status = readRegister(INA226_REG_MANUFACTURER, &manufacturer);
        ina226_id = manufacturer;
    }
    if (ina226_status == HAL_OK && ina226_id != INA226_MANUFACTURER_ID)
    {
        ina226_status = HAL_ERROR;
    }
    if (ina226_status == HAL_OK)
    {
        ina226_status = writeRegister(INA226_REG_CONFIG,
                                      INA226_CONFIG_CONTINUOUS);
    }
    if (ina226_status == HAL_OK)
    {
        ina226_status = readRegister(INA226_REG_CONFIG, &config);
    }
    if (ina226_status != HAL_OK || config != INA226_CONFIG_CONTINUOUS)
    {
        ina226_error_count++;
        return false;
    }

    ina226_initialized = true;
    return true;
}

static int16_t shuntRawToMilliamp(int16_t shunt_raw)
{
    int32_t rounded = shunt_raw;

    /* 2.5 uV / 0.08 ohm = 0.03125 mA = 1/32 mA per LSB. */
    rounded += rounded >= 0 ? 16 : -16;
    return (int16_t)(rounded / 32);
}

bool INA226_Sample(uint32_t now_ms)
{
    uint16_t bus_raw = 0U;
    uint16_t shunt_raw = 0U;
    HAL_StatusTypeDef bus_status;
    HAL_StatusTypeDef shunt_status;
    bool bus_ok = false;
    bool shunt_ok = false;

    if (!ina226_initialized)
    {
        return false;
    }

    bus_status = readRegister(INA226_REG_BUS_VOLTAGE, &bus_raw);
    shunt_status = readRegister(INA226_REG_SHUNT_VOLTAGE, &shunt_raw);
    ina226_status = bus_status != HAL_OK ? bus_status : shunt_status;

    if (bus_status == HAL_OK)
    {
        const uint32_t bus_mv = ((uint32_t)bus_raw * 5U + 2U) / 4U;
        if (bus_mv <= INA226_MAX_BUS_MV)
        {
            latest_bus_mv = (uint16_t)bus_mv;
            voltage_measured_at_ms = now_ms;
            voltage_available = true;
            bus_ok = true;
        }
    }

    if (shunt_status == HAL_OK)
    {
        const int16_t current_ma = shuntRawToMilliamp((int16_t)shunt_raw);
        if (current_ma >= -INA226_MAX_ABS_CURRENT_MA &&
            current_ma <= INA226_MAX_ABS_CURRENT_MA)
        {
            latest_current_ma = current_ma;
            current_measured_at_ms = now_ms;
            current_available = true;
            shunt_ok = true;
        }
    }

    voltage_available = bus_ok;
    current_available = shunt_ok;
    if (!bus_ok || !shunt_ok)
    {
        ina226_error_count++;
    }
    if (bus_status != HAL_OK || shunt_status != HAL_OK)
    {
        ina226_initialized = false;
    }

    return bus_ok && shunt_ok;
}

void INA226_GetMeasurement(uint32_t now_ms, INA226_Measurement *measurement)
{
    uint32_t oldest_age_ms = 0U;

    if (measurement == NULL)
    {
        return;
    }

    measurement->current_ma = INT16_MIN;
    measurement->bus_mv = UINT16_MAX;
    measurement->valid_flags = 0U;
    measurement->age_10ms = UINT8_MAX;

    if (current_available)
    {
        const uint32_t age_ms = now_ms - current_measured_at_ms;
        if (age_ms <= INA226_MAX_REPORTED_AGE_MS)
        {
            measurement->current_ma = latest_current_ma;
            measurement->valid_flags |= INA226_CURRENT_VALID;
            oldest_age_ms = age_ms;
        }
    }

    if (voltage_available)
    {
        const uint32_t age_ms = now_ms - voltage_measured_at_ms;
        if (age_ms <= INA226_MAX_REPORTED_AGE_MS)
        {
            measurement->bus_mv = latest_bus_mv;
            measurement->valid_flags |= INA226_VOLTAGE_VALID;
            if (age_ms > oldest_age_ms)
            {
                oldest_age_ms = age_ms;
            }
        }
    }

    if (measurement->valid_flags != 0U)
    {
        const uint32_t age_10ms = (oldest_age_ms + 9U) / 10U;
        measurement->age_10ms = age_10ms > 254U ? 254U : (uint8_t)age_10ms;
    }
}
