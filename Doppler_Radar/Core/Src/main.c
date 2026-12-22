/* USER CODE BEGIN Header */
/**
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
#include "adc.h"
#include "comp.h"
#include "dma.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>       // sprintf() for UART output formatting
#include "comparator.h"  // Task 4: COMP1 + TIM2 frequency measurement
#include "display.h"     // Task 5: 16x2 LCD + keypad menu UI
#include "processing.h"  // Task 6: 1024-pt FFT + Doppler speed calculation
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */
  char uartBuf[64];          // Formatted ASCII text buffer for UART2 logging
  int uartLen = 0;           // Number of characters to transmit over UART2
  uint32_t lastPrintMs = 0;  // Timestamp (ms) for 250 ms comparator UART pacing
  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_ADC1_Init();
  MX_USART2_UART_Init();
  MX_TIM3_Init();
  MX_ADC2_Init();
  MX_COMP1_Init();
  MX_TIM2_Init();
  /* USER CODE BEGIN 2 */

  // 1. Route COMP1 output internally to TIM2 CH4 and initialize the 16x2 LCD
  Comp_Init();     // Remap TIM2_CH4 input capture to COMP1 output
  Display_Init();  // Configure 4-bit GPIO LCD and show startup banner

  // 2. Run internal single-ended ADC self-calibration for both ADC1 and ADC2
  HAL_ADCEx_Calibration_Start(&hadc1, ADC_SINGLE_ENDED);  // Calibrate Doppler ADC1 (PC3)
  HAL_ADCEx_Calibration_Start(&hadc2, ADC_SINGLE_ENDED);  // Calibrate keypad ADC2 (PA0)

  // 3. Preload CMSIS-DSP 1024-point Real FFT twiddle tables
  Proc_Init();     // Initialize arm_rfft_fast_instance_f32 once at startup
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  Display_Draw();  // Draw initial speed screen before entering main loop
  while (1)
  {
    if (Display_GetMode() == MODE_ADC)
    {
      // 1. Start 1024-sample hardware-timed ADC1 DMA capture (4 kHz = 256 ms window)
      ADC_Start();
      while (ADC_IsDone() == 0 && Display_GetMode() == MODE_ADC)
      {
        Display_Update();  // Keep scanning keypad buttons while DMA fills buffer
      }
      ADC_Stop();          // Stop TIM3 and DMA cleanly once frame completes or mode changes

      // 2. If still in ADC mode, run 1024-pt FFT, update LCD, and show output to console via UART2
      if (Display_GetMode() == MODE_ADC)
      {
        RadarResult result = Proc_RunFFT(ADC_GetSamples());  // Compute peak Hz and speed (m/s)
        Display_SetAdcResult(result);                        // Refresh LCD with latest ADC reading

        // 3. Format and send ADC Doppler measurement to console (115200 bps)
        uartLen = sprintf(uartBuf, "ADC  f=%.1f Hz, v=%.2f m/s (%.1f km/h)\r\n",
                          result.freqHz, result.speedMps, result.speedMps * 3.6f);
        HAL_UART_Transmit(&huart2, (uint8_t *)uartBuf, uartLen, 100);
      }
    }
    else
    {
      // 1. Poll keypad buttons and refresh LCD every 250 ms (TIM2 ISR measures edges in background)
      Display_Update();

      // 2. Every 250 ms, read latest comparator frequency and show output to console via UART2
      if (HAL_GetTick() - lastPrintMs >= 250)
      {
        lastPrintMs = HAL_GetTick();
        float freqHz = 0.0f;
        if (Comp_GetFreq(&freqHz) == 1)  // Only transmit if a recent rising edge was detected
        {
          float speedMps = Proc_FreqToSpeed(freqHz);  // Convert Doppler frequency to m/s
          uartLen = sprintf(uartBuf, "COMP f=%.1f Hz, v=%.2f m/s (%.1f km/h)\r\n",
                            freqHz, speedMps, speedMps * 3.6f);
          HAL_UART_Transmit(&huart2, (uint8_t *)uartBuf, uartLen, 100);
        }
      }
    }

    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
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

  /** Configure the main internal regulator output voltage
  */
  if (HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM = 1;
  RCC_OscInitStruct.PLL.PLLN = 10;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV7;
  RCC_OscInitStruct.PLL.PLLQ = RCC_PLLQ_DIV2;
  RCC_OscInitStruct.PLL.PLLR = RCC_PLLR_DIV2;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_4) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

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
