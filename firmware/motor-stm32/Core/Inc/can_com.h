#ifndef CAN_COM_H
#define CAN_COM_H

#include "main.h"

extern volatile uint32_t can_rx_error_count;
extern volatile uint32_t can_tx_error_count;

void CAN_Com_Run(CAN_HandleTypeDef *can, I2C_HandleTypeDef *sensor,
                 TIM_HandleTypeDef *encoder, uint16_t motorBoot);

#endif
