#pragma once
#include <stdbool.h>
#include "stm32l4xx_hal.h"
extern UART_HandleTypeDef huart1;
void board_init(void);
bool board_button_pressed(void);
void board_led(bool on);
void board_fatal(void);
