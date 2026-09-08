#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
typedef struct { uint32_t RDR; } Registers;
typedef struct { Registers *Instance; } UART_HandleTypeDef;
extern UART_HandleTypeDef huart1;
#define UART_FLAG_ORE 1
#define UART_FLAG_RXNE 2
#define HAL_OK 0
#define __HAL_UART_GET_FLAG(h, f) (0)
#define __HAL_UART_CLEAR_OREFLAG(h) ((void)0)
uint32_t HAL_GetTick(void);
int HAL_UART_Transmit(UART_HandleTypeDef *, uint8_t *, uint16_t, uint32_t);
