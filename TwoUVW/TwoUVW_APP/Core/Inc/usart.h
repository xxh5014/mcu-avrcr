/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    usart.h
  * @brief   This file contains all the function prototypes for
  *          the usart.c file
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __USART_H__
#define __USART_H__

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* USER CODE BEGIN Includes */
#include "stdio.h"
#include "string.h"
#include "stdarg.h"
#include "protocol.h"
/* USER CODE END Includes */

extern UART_HandleTypeDef huart5;

extern UART_HandleTypeDef huart2;

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

void MX_UART5_Init(void);
void MX_USART2_UART_Init(void);

/* USER CODE BEGIN Prototypes */
typedef enum {
	SERIAL_N_DEBUG = 0,
	SERIAL_N_MAIN,
	USART_T_N_QTY,
} SERIAL_NUMBER;
typedef enum {
	SERIAL_SEND_DATA_READY = 1,
	SERIAL_SEND_NO_READY = -1,
	SERIAL_SENDING = -10,
	SERIAL_SEND_DMA_NO_READY = -20,
	SERIAL_SEND_WRITE_OVERFLOW = -30,
} SERIAL_STATUS;

struct USART_T{
	UART_HandleTypeDef *huart;
	DMA_HandleTypeDef *hdma_rx;
	DMA_HandleTypeDef *hdma_tx;
	uint8_t tx_mode;
	uint8_t *tx_buf;
	//uint8_t *temp_buf;
	uint16_t tx_buf_size;
	uint16_t rx_buf_size;
	uint8_t *rx_buf;
	//uint8_t *dma_rx_pbuf;
	uint16_t write_index;
	uint16_t tx_index;
	uint16_t rx_index;
	uint16_t prev_rx_index;
	uint16_t read_index;
	uint8_t tx_flag:1;
	uint32_t rx_timeout;
	uint8_t rx;
	PROTOCAL_STRUCT protocol;
	uint8_t protocol_numb;
	uint32_t write_addr[10];
	uint32_t write_len[10];
};
extern __IO struct USART_T usart_t_n[USART_T_N_QTY];

void init_usart();
PROTOCAL_STRUCT * usart_rx_handle_ms(uint8_t id);
void serial_tx(uint8_t id, uint8_t* buf, uint8_t size);
uint8_t myprint(uint8_t id, char *format, ...);
int usart_send(int id);
uint8_t usart_write(uint8_t id, uint8_t *buf, uint16_t size);
void set_protocol_numb(uint8_t id, uint8_t protocol_numb);
int get_usart_status(int id);
/* USER CODE END Prototypes */

#ifdef __cplusplus
}
#endif

#endif /* __USART_H__ */

