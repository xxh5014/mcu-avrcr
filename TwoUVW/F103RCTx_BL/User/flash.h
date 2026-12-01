/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    can.h
  * @brief   This file contains all the function prototypes for
  *          the can.c file
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2024 STMicroelectronics.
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
#ifndef __FLASH__
#define __FLASH__

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
typedef enum {
    false = 0,
    true = 1
} bool;

#define FLASH_SIZE_KB ((uint32_t)*((uint16_t *)FLASHSIZE_BASE))
#define PAGE_START_ADDRESS	0x8000000
//#define BOOTLOADER_PARAM_ADDRESS		0x8007800
#define APP_START_ADDRESS		0x8006000
#define APP_PAGE_SIZE_KB	 128//(FLASH_SIZE_KB-(APP_START_ADDRESS-PAGE_START_ADDRESS)/1024)

#define APP_FLASH_START_PAGE 25
#define SETTING1_HX711_INDUCTION_VALUE 125

extern bool flashEaseWriteData(int start_page, uint32_t *data, size_t len);
extern bool flash_ease_1kb(uint32_t start_address, uint32_t page_cnt);
extern bool flash_write_halfword(int start_page, uint16_t *data, size_t len);

extern void flash_read_u16_data(int start_address, uint16_t *data, size_t len);



#ifdef __cplusplus
}
#endif

#endif /*  */

