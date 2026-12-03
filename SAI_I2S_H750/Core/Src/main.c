/* USER CODE BEGIN Header */
/** nslookup google.com
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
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
#include "main.h"
#include "dma.h"
#include "i2s.h"
#include "sai.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "embedfire.h"
#include "voice.h"
#include "arm_math.h"
#include <math.h>
#include <stdint.h>
#include "spectrum.h"
#include "notch.h"
#include "digital_filter.h"
#include "mixing.h"
#include "formant.h"
#include "rust_demo.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define AUDIO_MODE_MIXING          0U
#define AUDIO_MODE_VOICE_CHANGE    1U
#define AUDIO_MODE                 AUDIO_MODE_VOICE_CHANGE

#define VOICE_PITCH_RATIO          1.3f  //0.5–2.0
#define VOICE_FORMANT_RATIO        1.1f  //0.7–1.4

#if (AUDIO_MODE != AUDIO_MODE_MIXING) && \
    (AUDIO_MODE != AUDIO_MODE_VOICE_CHANGE)
#error "Unsupported AUDIO_MODE"
#endif

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
void PeriphCommonClock_Config(void);
static void MPU_Config(void);
/* USER CODE BEGIN PFP */
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
/*
test psola+lpc+formant shifting
#include "formant.h"
#include "i2s.h"

static int16_t voice_output[MIC_MONO_BUFFER_SIZE];

if (mic_mono_buffer_size[0] == MIC_MONO_BUFFER_SIZE) {
    VoiceChange_Status status = VoiceChange_Process(
        mic_mono_buffer[0],             // 输入：单声道 int16 PCM
        voice_output,                   // 输出：变声后的单声道 PCM
        MIC_MONO_BUFFER_SIZE,
        (uint32_t)SAMPLE_RATE,
        1.20f,                           // 音高提高约 20%
        1.08f                            // LPC 谱包络向高频移动约 8%
    );

    if (status == VOICE_CHANGE_OK) {
        // 将 voice_output 接入你的音频播放/输出流程
    } else {
        // 处理错误；例如记录状态或跳过当前块
    }

    mic_mono_buffer_size[0] = 0;
}
*/

int handle_sai(volatile SAI_QUEUE_STRUCT *sai_queue, volatile int16_t *i16_buf) {//指针传递，最好用volatile修饰，否则会导致编译器优化，导致指针失效
  volatile uint8_t sai_read_index = sai_queue->read_index;
  if(sai_read_index != sai_queue->write_index) {
    volatile int32_t *samples = sai_queue->samples[sai_read_index];

    for(int i=0; i<STEREO_HALF_FRAME_SIZE; i++) {
      i16_buf[i] = (int16_t)(samples[i] >> 8);
    }
    
    __DMB();

    sai_read_index++;
    if(sai_read_index>=SAI_QUEUE_CNT)
      sai_read_index = 0;
    sai_queue->read_index = sai_read_index;
      //embedfire_send_actual_val(0x01, sai_queue->read_index);
      //embedfire_send_actual_val(0x02, sai_queue->write_index);
    //myprint(SERIAL_N_DEBUG, "ri: %d,  wi:%d\r\n", sai_queue->read_index, sai_queue->write_index);
    return STEREO_HALF_FRAME_SIZE;
  }
  return 0;
}
/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */
  int i, iret;
  uint32_t timer_2000ms, timer_1000ms, timer_100ms, timer_10ms, prev_tick, tick_temp;
  uint32_t u32a, index;
  
  volatile int16_t stereo_buf[STEREO_FRAME_SIZE];
  static int16_t voice_input[MONO_HALF_FRAME_SIZE];
  static int16_t voice_output[MONO_HALF_FRAME_SIZE];
  static int16_t voice_stereo_output[STEREO_HALF_FRAME_SIZE];
  /* USER CODE END 1 */

  /* MPU Configuration--------------------------------------------------------*/
  MPU_Config();

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* Configure the peripherals common clocks */
  PeriphCommonClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_I2S2_Init();
  MX_USART2_UART_Init();
  MX_SAI1_Init();
  /* USER CODE BEGIN 2 */
  init_usart();
  if (rust_demo_run() != 0) {
    Error_Handler();
  }
  init_i2s();
  init_sai();
//
  Generate_Sine(stereo_buf, TONE_FREQ, AMPLITUDE);
  push_i2s_stereo(&i2s1_stereo_queue, stereo_buf);


  timer_10ms = 0;
  timer_1000ms = 0;
  timer_2000ms = 0;
  tick_temp = 0;
  prev_tick = HAL_GetTick();

  lowpass4_init(SAMPLE_RATE, 600.0f);

  init_fft();

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
		usart_send(SERIAL_N_DEBUG);

#if AUDIO_MODE == AUDIO_MODE_VOICE_CHANGE
    iret = handle_sai(&sai1A_audio_queue, stereo_buf);
    if(iret>0) {
      for (uint32_t frame = 0U; frame < MONO_HALF_FRAME_SIZE; ++frame) {
        voice_input[frame] = stereo_buf[2U * frame];
      }

      VoiceChange_Status status = VoiceChange_Process(
        voice_input,
        voice_output,
        MONO_HALF_FRAME_SIZE,
        (uint32_t)SAMPLE_RATE,
        VOICE_PITCH_RATIO,
        VOICE_FORMANT_RATIO);

      //for(i=0; i<STEREO_HALF_FRAME_SIZE; i++) {
      //  voice_output[i] = voice_input[i];
      //}

      if (status == VOICE_CHANGE_OK) {
        for (uint32_t frame = 0U; frame < MONO_HALF_FRAME_SIZE; ++frame) {
          voice_stereo_output[2U * frame] = voice_output[frame];
          voice_stereo_output[2U * frame + 1U] = voice_output[frame];
        }
        push_i2s_stereo(&i2s1_stereo_queue, voice_stereo_output);
      } else {
        myprint(SERIAL_N_DEBUG, "VoiceChange failed: %d\r\n", (int)status);
      }
    }
#elif AUDIO_MODE == AUDIO_MODE_MIXING
    iret = handle_sai(&sai1A_audio_queue, stereo_buf);
    if(iret>0) {
      mixing_push_to_queue(&mixing_mono_queue_1, stereo_buf, 0);
    }


    iret = handle_sai(&sai1B_audio_queue, stereo_buf);
    if(iret>0) {
      //mixing_push_to_queue(&mixing_mono_queue_2, stereo_buf, 1);
    }

    handle_mixing();
#endif
    //if(iret>0)push_i2s_stereo(&i2s1_stereo_queue, stereo_buf);
    //myprint(SERIAL_N_DEBUG, "iret: %d\r\n", iret);
    pop_i2s_stereo(&i2s1_stereo_queue);
    
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    
    if(uwTick != prev_tick) {
      tick_temp = uwTick-prev_tick;
      prev_tick = uwTick;
      timer_10ms += tick_temp;
      if(timer_10ms >= 10) {
        timer_10ms = 0;
      }

      timer_100ms += tick_temp;
      if(timer_100ms >= 100) {
        timer_100ms = 0;
      }
      timer_1000ms += tick_temp;
      if(timer_1000ms >= 1000) {
        timer_1000ms = 0;
      }
/*
      if (sai_a_it_half_cnt != 0U) {
        sai_a_it_half_cnt = 0;
        if (HAL_I2S_GetState(&hi2s2) == HAL_I2S_STATE_READY) {
          copy_24to16((int32_t *)sai_a_rx_buffer,0U, 0, 0U, 0);

          int16_t *intput_stereo = audio_stereo_buffer;
          int16_t *background_pcm = audio_stereo_buffer;

          mixing_stereo(intput_stereo, 0,
              background_pcm, 1,
              output_stereo1, 0,
              I2S_FRAME_NUM, 1);

          __HAL_I2S_CLEAR_UDRFLAG(&hi2s2);
          HAL_StatusTypeDef ret = HAL_I2S_Transmit_IT(&hi2s2, (uint16_t *)(output_stereo1), I2S_FRAME_NUM);
          if (ret != HAL_OK) {
            myprint(SERIAL_N_DEBUG, "I2S first-half transmit failed: %d\r\n", ret);
          }
        }
      } else if (sai_a_it_cnt != 0U) {
        sai_a_it_cnt = 0;

        if (HAL_I2S_GetState(&hi2s2) == HAL_I2S_STATE_READY) {
          copy_24to16((int32_t *)sai_a_rx_buffer, I2S_FRAME_NUM, 0, I2S_FRAME_NUM, 0);

          int16_t *intput_stereo = audio_stereo_buffer+I2S_FRAME_NUM;
          int16_t *background_pcm = audio_stereo_buffer+I2S_FRAME_NUM;

          mixing_stereo(intput_stereo, 0,
              background_pcm, 1,
              output_stereo2, 0,
              I2S_FRAME_NUM, 1);

          __HAL_I2S_CLEAR_UDRFLAG(&hi2s2);
          HAL_StatusTypeDef ret = HAL_I2S_Transmit_IT(&hi2s2, (uint16_t *)(output_stereo2), I2S_FRAME_NUM);
          if (ret != HAL_OK) {
            myprint(SERIAL_N_DEBUG, "I2S first-half transmit failed: %d\r\n", ret);
          }
        }
      }
*/

        //const volatile int16_t *intput_stereo = audio_stereo_buffer;
        //if (HAL_I2S_GetState(&hi2s2) == HAL_I2S_STATE_READY) {
        //  __HAL_I2S_CLEAR_UDRFLAG(&hi2s2);
        //  HAL_StatusTypeDef ret = HAL_I2S_Transmit_IT(&hi2s2, (uint16_t *)(intput_stereo), I2S_FRAME_NUM);
        //  if (ret != HAL_OK) {
        //    myprint(SERIAL_N_DEBUG, "I2S first-half transmit failed: %d\r\n", ret);
        //  }
        //}
        //const volatile int16_t *intput_stereo = audio_stereo_buffer+I2S_FRAME_NUM;
        //if (HAL_I2S_GetState(&hi2s2) == HAL_I2S_STATE_READY) {
        //  __HAL_I2S_CLEAR_UDRFLAG(&hi2s2);
        //  HAL_StatusTypeDef ret = HAL_I2S_Transmit_IT(&hi2s2, (uint16_t *)(intput_stereo), I2S_FRAME_NUM);
        //  if (ret != HAL_OK) {
        //    myprint(SERIAL_N_DEBUG, "I2S first-half transmit failed: %d\r\n", ret);
        //  }
        //}

      //multipeak_spectrum_test();
      //spectrum_test();


/*
      if(sai_b_it_half_cnt) {
        sai_b_it_half_cnt = 0;
        sai_slot = 1;
        for(i=0; i<I2S_FRAME_NUM_HALF; i++) {
          index = i*2+sai_slot;
          int16_t i16 = sai_b_rx_buffer[index]>>8;//i24_to_i16(sai_b_rx_buffer[index])*2;
          audio_stereo_buffer[index] = i16;
        }
        int32_t sai_latest_sample = audio_stereo_buffer[sai_slot];//sai_decode_sample(sai_rx_buffer[SAI_VALID_SLOT]);
        embedfire_send_actual_val(0x02, sai_latest_sample);
      } else if(sai_b_it_cnt) {
        sai_b_it_cnt = 0;
        sai_slot = 1;
        for(i=0; i<I2S_FRAME_NUM_HALF; i++) {
          index = i*2+sai_slot+I2S_FRAME_NUM;
          int16_t i16 = sai_b_rx_buffer[index]>>8;//i24_to_i16(sai_b_rx_buffer[index])*2;
          audio_stereo_buffer[index] = i16;
        }
        int32_t sai_latest_sample = audio_stereo_buffer[I2S_FRAME_NUM+sai_slot];//sai_decode_sample(sai_rx_buffer[4410+SAI_VALID_SLOT]);
        embedfire_send_actual_val(0x02, sai_latest_sample);
      }

*/
    }
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Supply configuration update enable
  */
  HAL_PWREx_ConfigSupply(PWR_LDO_SUPPLY);

  /** Configure the main internal regulator output voltage
  */
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE0);

  while(!__HAL_PWR_GET_FLAG(PWR_FLAG_VOSRDY)) {}

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 5;
  RCC_OscInitStruct.PLL.PLLN = 192;
  RCC_OscInitStruct.PLL.PLLP = 2;
  RCC_OscInitStruct.PLL.PLLQ = 15;
  RCC_OscInitStruct.PLL.PLLR = 2;
  RCC_OscInitStruct.PLL.PLLRGE = RCC_PLL1VCIRANGE_2;
  RCC_OscInitStruct.PLL.PLLVCOSEL = RCC_PLL1VCOWIDE;
  RCC_OscInitStruct.PLL.PLLFRACN = 0;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2
                              |RCC_CLOCKTYPE_D3PCLK1|RCC_CLOCKTYPE_D1PCLK1;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.SYSCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB3CLKDivider = RCC_APB3_DIV2;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_APB1_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_APB2_DIV2;
  RCC_ClkInitStruct.APB4CLKDivider = RCC_APB4_DIV2;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_4) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief Peripherals Common Clock Configuration
  * @retval None
  */
void PeriphCommonClock_Config(void)
{
  RCC_PeriphCLKInitTypeDef PeriphClkInitStruct = {0};

  /** Initializes the peripherals clock
  */
  PeriphClkInitStruct.PeriphClockSelection = RCC_PERIPHCLK_SAI1;
  PeriphClkInitStruct.PLL2.PLL2M = 13;
  PeriphClkInitStruct.PLL2.PLL2N = 409;
  PeriphClkInitStruct.PLL2.PLL2P = 6;
  PeriphClkInitStruct.PLL2.PLL2Q = 2;
  PeriphClkInitStruct.PLL2.PLL2R = 2;
  PeriphClkInitStruct.PLL2.PLL2RGE = RCC_PLL2VCIRANGE_0;
  PeriphClkInitStruct.PLL2.PLL2VCOSEL = RCC_PLL2VCOWIDE;
  PeriphClkInitStruct.PLL2.PLL2FRACN = 0;
  PeriphClkInitStruct.Sai1ClockSelection = RCC_SAI1CLKSOURCE_PLL2;
  if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInitStruct) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */
/* USER CODE END 4 */

 /* MPU Configuration */

void MPU_Config(void)
{
  MPU_Region_InitTypeDef MPU_InitStruct = {0};

  /* Disables the MPU */
  HAL_MPU_Disable();

  /** Initializes and configures the Region and the memory to be protected
  */
  MPU_InitStruct.Enable = MPU_REGION_ENABLE;
  MPU_InitStruct.Number = MPU_REGION_NUMBER0;
  MPU_InitStruct.BaseAddress = 0x0;
  MPU_InitStruct.Size = MPU_REGION_SIZE_4GB;
  MPU_InitStruct.SubRegionDisable = 0x87;
  MPU_InitStruct.TypeExtField = MPU_TEX_LEVEL0;
  MPU_InitStruct.AccessPermission = MPU_REGION_NO_ACCESS;
  MPU_InitStruct.DisableExec = MPU_INSTRUCTION_ACCESS_DISABLE;
  MPU_InitStruct.IsShareable = MPU_ACCESS_SHAREABLE;
  MPU_InitStruct.IsCacheable = MPU_ACCESS_NOT_CACHEABLE;
  MPU_InitStruct.IsBufferable = MPU_ACCESS_NOT_BUFFERABLE;

  HAL_MPU_ConfigRegion(&MPU_InitStruct);
  /* Enables the MPU */
  HAL_MPU_Enable(MPU_PRIVILEGED_DEFAULT);

}

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
