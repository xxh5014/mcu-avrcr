/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    usart.c
  * @brief   This file provides code for the configuration
  *          of the USART instances.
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
/* Includes ------------------------------------------------------------------*/
#include "usart.h"

/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

UART_HandleTypeDef huart2;

/* USART2 init function */

void MX_USART2_UART_Init(void)
{

  /* USER CODE BEGIN USART2_Init 0 */

  /* USER CODE END USART2_Init 0 */

  /* USER CODE BEGIN USART2_Init 1 */

  /* USER CODE END USART2_Init 1 */
  huart2.Instance = USART2;
  huart2.Init.BaudRate = 115200;
  huart2.Init.WordLength = UART_WORDLENGTH_8B;
  huart2.Init.StopBits = UART_STOPBITS_1;
  huart2.Init.Parity = UART_PARITY_NONE;
  huart2.Init.Mode = UART_MODE_TX_RX;
  huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart2.Init.OverSampling = UART_OVERSAMPLING_16;
  huart2.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
  huart2.Init.ClockPrescaler = UART_PRESCALER_DIV1;
  huart2.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
  if (HAL_UART_Init(&huart2) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_SetTxFifoThreshold(&huart2, UART_TXFIFO_THRESHOLD_1_8) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_SetRxFifoThreshold(&huart2, UART_RXFIFO_THRESHOLD_1_8) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_DisableFifoMode(&huart2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART2_Init 2 */

  /* USER CODE END USART2_Init 2 */

}

void HAL_UART_MspInit(UART_HandleTypeDef* uartHandle)
{

  GPIO_InitTypeDef GPIO_InitStruct = {0};
  RCC_PeriphCLKInitTypeDef PeriphClkInitStruct = {0};
  if(uartHandle->Instance==USART2)
  {
  /* USER CODE BEGIN USART2_MspInit 0 */

  /* USER CODE END USART2_MspInit 0 */

  /** Initializes the peripherals clock
  */
    PeriphClkInitStruct.PeriphClockSelection = RCC_PERIPHCLK_USART2;
    PeriphClkInitStruct.Usart234578ClockSelection = RCC_USART234578CLKSOURCE_D2PCLK1;
    if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInitStruct) != HAL_OK)
    {
      Error_Handler();
    }

    /* USART2 clock enable */
    __HAL_RCC_USART2_CLK_ENABLE();

    __HAL_RCC_GPIOA_CLK_ENABLE();
    /**USART2 GPIO Configuration
    PA2     ------> USART2_TX
    PA3     ------> USART2_RX
    */
    GPIO_InitStruct.Pin = GPIO_PIN_2|GPIO_PIN_3;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    GPIO_InitStruct.Alternate = GPIO_AF7_USART2;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    /* USART2 interrupt Init */
    HAL_NVIC_SetPriority(USART2_IRQn, 0, 0);
    HAL_NVIC_EnableIRQ(USART2_IRQn);
  /* USER CODE BEGIN USART2_MspInit 1 */

  /* USER CODE END USART2_MspInit 1 */
  }
}

void HAL_UART_MspDeInit(UART_HandleTypeDef* uartHandle)
{

  if(uartHandle->Instance==USART2)
  {
  /* USER CODE BEGIN USART2_MspDeInit 0 */

  /* USER CODE END USART2_MspDeInit 0 */
    /* Peripheral clock disable */
    __HAL_RCC_USART2_CLK_DISABLE();

    /**USART2 GPIO Configuration
    PA2     ------> USART2_TX
    PA3     ------> USART2_RX
    */
    HAL_GPIO_DeInit(GPIOA, GPIO_PIN_2|GPIO_PIN_3);

    /* USART2 interrupt Deinit */
    HAL_NVIC_DisableIRQ(USART2_IRQn);
  /* USER CODE BEGIN USART2_MspDeInit 1 */

  /* USER CODE END USART2_MspDeInit 1 */
  }
}

/* USER CODE BEGIN 1 */

typedef enum {
	TX_IT_MODE = 1,
	TX_DMA_MODE,
	TX_WAIT_MODE,
} TX_MODE_ENUM;


#define RX_TIMEOUT_MS 10

#define USART_DEBUG_SEND_BUF_SIZE	1024
#define USART_DEBUG_RECV_BUF_SIZE	512
#define USART_DEBUG_PROTOCOL_DATA_SIZE	512
static uint8_t debug_tx_buf[USART_DEBUG_SEND_BUF_SIZE];
static uint8_t debug_rx_buf[USART_DEBUG_RECV_BUF_SIZE];
//static uint8_t debug_temp_buf[USART_DEBUG_SEND_BUF_SIZE];
static uint8_t debug_protocol_data_buf[USART_DEBUG_PROTOCOL_DATA_SIZE];

#define USART_MAIN_SEND_BUF_SIZE	512
#define USART_MAIN_RECV_BUF_SIZE	512
#define USART_MAIN_PROTOCOL_DATA_SIZE	512
static uint8_t main_tx_buf[USART_MAIN_SEND_BUF_SIZE];
static uint8_t main_rx_buf[USART_MAIN_RECV_BUF_SIZE];
//static uint8_t main_temp_buf[USART_MAIN_SEND_BUF_SIZE];
static uint8_t main_protocol_data_buf[USART_MAIN_PROTOCOL_DATA_SIZE];


__IO struct USART_T usart_t_n[USART_T_N_QTY];

void init_usart() {
	PROTOCAL_STRUCT *protocol;

	usart_t_n[SERIAL_N_DEBUG].huart = &huart2;
	usart_t_n[SERIAL_N_DEBUG].hdma_rx = NULL;//&hdma_usart1_rx;
	usart_t_n[SERIAL_N_DEBUG].tx_mode = TX_IT_MODE;
	usart_t_n[SERIAL_N_DEBUG].tx_buf_size = USART_DEBUG_SEND_BUF_SIZE;
	usart_t_n[SERIAL_N_DEBUG].rx_buf_size = USART_DEBUG_RECV_BUF_SIZE;
	usart_t_n[SERIAL_N_DEBUG].tx_buf = debug_tx_buf;
	//usart_t_n[SERIAL_N_DEBUG].temp_buf = debug_temp_buf;
	usart_t_n[SERIAL_N_DEBUG].rx_buf = debug_rx_buf;
	protocol = (PROTOCAL_STRUCT *)&(usart_t_n[SERIAL_N_DEBUG].protocol);
	protocol_init(protocol, (uint8_t*)debug_protocol_data_buf, USART_DEBUG_PROTOCOL_DATA_SIZE);

	for(int id=0; id<USART_T_N_QTY; id++) {
		usart_t_n[id].write_index = 0;
		usart_t_n[id].tx_index = 0;
		usart_t_n[id].rx_index = 0;
		usart_t_n[id].read_index = 0;
		usart_t_n[id].rx_timeout = 0;
		usart_t_n[id].tx_flag = 0;
		usart_t_n[id].protocol_numb = 0;
		if(usart_t_n[id].hdma_rx) {
			HAL_UART_Receive_DMA(usart_t_n[id].huart, (uint8_t*)usart_t_n[id].rx_buf, usart_t_n[id].rx_buf_size);
		} else {
			HAL_UART_Receive_IT(usart_t_n[id].huart, (uint8_t *)&(usart_t_n[id].rx), 1);
		}
	}
}

void set_protocol_numb(uint8_t id, uint8_t protocol_numb) {
	usart_t_n[id].protocol_numb = protocol_numb;
}

void serial_tx(uint8_t id, uint8_t* buf, uint8_t size) {
	HAL_UART_Transmit(usart_t_n[id].huart, buf, size, 0xFFF);
}

uint8_t usart_write(uint8_t id, uint8_t *buf, uint16_t size) {
	if((usart_t_n[id].write_index+size)>usart_t_n[id].tx_buf_size) {
		//uint16_t _size = usart_t_n[id].tx_buf_size-usart_t_n[id].write_index;
		//if(_size) size = _size;
		//else usart_t_n[id].write_index = 0;
    	return -1;
	}
	for(int i=0; i<size; i++) {
		usart_t_n[id].tx_buf[usart_t_n[id].write_index++] = buf[i];
	}
	return 0;
}

uint8_t myprint(uint8_t id, char *format, ...) {
	char msg_buf[1024];
	va_list arg_list;
	va_start(arg_list, format);
	int len = vsnprintf(msg_buf, sizeof(msg_buf), format, arg_list);
	va_end(arg_list);

  	//if (len < 0)
    //  return 0;
	return usart_write(id, (uint8_t *)msg_buf, len);
}

uint8_t serial_send(int id, uint8_t* buf, uint32_t size) {
	if(usart_t_n[id].huart->gState != HAL_UART_STATE_READY) {
		return SERIAL_SEND_NO_READY;
	}
	switch(usart_t_n[id].tx_mode) {
		case TX_IT_MODE:{
			HAL_UART_Transmit_IT(usart_t_n[id].huart, (uint8_t *)buf, size);
		} break;
		case TX_DMA_MODE:{
			if(HAL_DMA_GetState(usart_t_n[id].hdma_tx) != HAL_DMA_STATE_READY) return SERIAL_SEND_DMA_NO_READY;
			__HAL_DMA_DISABLE(usart_t_n[id].hdma_tx);
			HAL_UART_Transmit_DMA(usart_t_n[id].huart, (uint8_t *)buf, size);
		} break;
		case TX_WAIT_MODE:{
			HAL_UART_Transmit(usart_t_n[id].huart, (uint8_t *)buf, size, 0xFFF);
		} break;
	}
	return 0;
}

int get_usart_status(int id) {
	if(usart_t_n[id].write_index) return SERIAL_SEND_DATA_READY;
	if(usart_t_n[id].huart->gState == HAL_UART_STATE_READY && __HAL_UART_GET_FLAG(usart_t_n[id].huart, UART_FLAG_TC)) {
		return 0;
	} else return SERIAL_SENDING;
}
int usart_send(int id) {
	__IO uint16_t send_size, i;
	
	if(usart_t_n[id].huart->gState != HAL_UART_STATE_READY) {
		return SERIAL_SEND_NO_READY;
	}
	if(usart_t_n[id].write_index) {
		//for(i=0; i<usart_t_n[id].write_index; i++) {
		//	usart_t_n[id].temp_buf[i] = usart_t_n[id].tx_buf[i];
		//}
		send_size = usart_t_n[id].write_index;
		usart_t_n[id].write_index = 0;

		switch(usart_t_n[id].tx_mode) {
			case TX_IT_MODE:{
				HAL_UART_Transmit_IT(usart_t_n[id].huart, (uint8_t *)usart_t_n[id].tx_buf, send_size);
			} break;
			case TX_DMA_MODE:{
				if(HAL_DMA_GetState(usart_t_n[id].hdma_tx) != HAL_DMA_STATE_READY) return SERIAL_SEND_DMA_NO_READY;
				//__HAL_DMA_DISABLE(usart_t_n[id].hdma_tx);
				HAL_UART_Transmit_DMA(usart_t_n[id].huart, (uint8_t *)usart_t_n[id].tx_buf, send_size);
			} break;
			case TX_WAIT_MODE:{
				HAL_UART_Transmit(usart_t_n[id].huart, (uint8_t *)usart_t_n[id].tx_buf, send_size, 0xFFF);
			} break;
		}
		usart_t_n[id].tx_flag = 1;
		return send_size;
	}
	if(usart_t_n[id].huart->gState == HAL_UART_STATE_READY && __HAL_UART_GET_FLAG(usart_t_n[id].huart, UART_FLAG_TC)) {
		return 0;
	} else return SERIAL_SENDING;
}

void HAL_UART_TxCpltCallback(UART_HandleTypeDef *huart) {
	int id;
	for(id=0; id<USART_T_N_QTY; id++) {
		if(huart == usart_t_n[id].huart) {
			usart_t_n[id].tx_flag = 0;
			return;
		}
	}
}

PROTOCAL_STRUCT * usart_rx_handle_ms(uint8_t id) {
	uint8_t udata, u8_temp;
	u8_temp = 0xFF;
	PROTOCAL_STRUCT *protocol;
	protocol = (PROTOCAL_STRUCT *)&(usart_t_n[id].protocol);

	if(usart_t_n[id].rx_timeout) {
		usart_t_n[id].rx_timeout--;
	}

	if(usart_t_n[id].hdma_rx) {
		usart_t_n[id].rx_index = usart_t_n[id].rx_buf_size - __HAL_DMA_GET_COUNTER(usart_t_n[id].hdma_rx);
	}

	while(usart_t_n[id].read_index != usart_t_n[id].rx_index) {
		udata = usart_t_n[id].rx_buf[usart_t_n[id].read_index++];
		if(usart_t_n[id].read_index >= usart_t_n[id].rx_buf_size)
			usart_t_n[id].read_index = 0;

		switch(id) {
			case SERIAL_N_DEBUG:{
				//HAL_UART_Transmit(usart_t_n[SERIAL_N_MAIN].huart, (uint8_t *)&udata, 1, 0xFFF);
				//
				//udata = ~udata;
				//HAL_UART_Transmit(usart_t_n[SERIAL_N_DEBUG].huart, (uint8_t *)&udata, 1, 0xFFF);
				u8_temp = parsing_2X3X(usart_t_n[SERIAL_N_DEBUG].rx_timeout, udata, protocol);//parsing_A6
				if(!u8_temp) {
					return protocol;
				}
			} break;
		}

		usart_t_n[id].rx_timeout = RX_TIMEOUT_MS;
	}
	return protocol;
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart) {
	int id;
	for(id=0; id<USART_T_N_QTY; id++) {
		if(usart_t_n[id].hdma_rx) continue;
		if(huart->Instance == usart_t_n[id].huart->Instance) {
			usart_t_n[id].rx_buf[usart_t_n[id].rx_index++] = usart_t_n[id].rx;
			if(usart_t_n[id].rx_index >= usart_t_n[id].rx_buf_size)
				usart_t_n[id].rx_index = 0;
			HAL_UART_Receive_IT(usart_t_n[id].huart, (uint8_t *)&(usart_t_n[id].rx), 1);
			return;
		}
	}
}
/* USER CODE END 1 */

