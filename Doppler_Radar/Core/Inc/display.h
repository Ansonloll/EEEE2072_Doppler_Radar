/*
 * display.h
 * Task 5: 16x2 LCD display, keypad button reading, and unit/mode menu UI.
 */

#ifndef DISPLAY_H
#define DISPLAY_H

#include "processing.h"

// Active Doppler sensing mode selectable from the Mode menu
typedef enum
{
  MODE_ADC = 0,  // Task 3 + 6: ADC1 DMA capture + 1024-pt FFT
  MODE_COMP      // Task 4: COMP1 + TIM2 CH4 hardware frequency measurement
} RadarMode;

void Display_Init(void);                        // Initialize 16x2 LCD in 4-bit mode
void Display_Draw(void);                        // Render active UI page to LCD
void Display_SetAdcResult(RadarResult result);  // Store latest ADC FFT result and refresh LCD
void Display_Update(void);                      // Poll keypad buttons (5 ms) and COMP refresh (250 ms)
RadarMode Display_GetMode(void);                // Return active sensing mode (MODE_ADC / MODE_COMP)

#endif
