/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    adc.h
  * @brief   This file contains all the function prototypes for
  *          the adc.c file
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
#ifndef __ADC_H__
#define __ADC_H__

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* USER CODE BEGIN Includes */
/* USER CODE END Includes */

extern ADC_HandleTypeDef hadc1;

extern ADC_HandleTypeDef hadc2;

/* USER CODE BEGIN Private defines */
#define ADC_SAMPLE_COUNT     1024  // Number of samples per FFT frame (2^10 = 256 ms window)
#define ADC_SAMPLE_RATE_HZ   4000  // TIM3 hardware trigger sampling rate (4 kHz, Nyquist = 2 kHz)
/* USER CODE END Private defines */

void MX_ADC1_Init(void);
void MX_ADC2_Init(void);

/* USER CODE BEGIN Prototypes */
void ADC_Start(void);          // Arm ADC1 DMA1 Ch1 and start 4 kHz TIM3 triggers
void ADC_Stop(void);           // Stop TIM3 triggers and disable ADC1 DMA transfer
int ADC_IsDone(void);          // Return 1 when 1024 samples are ready, else 0
uint16_t *ADC_GetSamples(void); // Return pointer to captured 1024-sample buffer
/* USER CODE END Prototypes */

#ifdef __cplusplus
}
#endif

#endif /* __ADC_H__ */

