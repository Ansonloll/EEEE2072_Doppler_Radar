/*
 * display.c
 * Task 5: Controls the 16x2 LCD Keypad Shield (4-bit GPIO + ADC2 button ladder).
 * - LEFT button:  open/close Unit menu (km/h, m/s, mph) or exit Mode menu
 * - RIGHT button: open Mode menu (ADC / COMP) or confirm selected mode
 * - UP / DOWN:    cycle options inside the active menu
 */

#include "display.h"
#include "adc.h"
#include "comparator.h"
#include "lcd16x2_v2.h"
#include "main.h"
#include <stdio.h>

// Keypad buttons decoded from the ADC2 resistor ladder on PA0
typedef enum
{
  BTN_NONE = 0,  // No button pressed
  BTN_RIGHT,     // Open Mode menu or confirm selected mode
  BTN_UP,        // Cycle menu option upward
  BTN_DOWN,      // Cycle menu option downward
  BTN_LEFT       // Open/close Unit menu or exit Mode menu
} Button;

// Selectable display speed units
typedef enum
{
  UNIT_KMH = 0,  // Kilometres per hour (m/s x 3.6)
  UNIT_MPS,      // Metres per second   (m/s x 1.0)
  UNIT_MPH,      // Miles per hour      (m/s x 2.236936)
  UNIT_COUNT     // Total number of supported units
} SpeedUnit;

// Active LCD screen state machine pages
typedef enum
{
  PAGE_SPEED = 0,  // Live Doppler speed and frequency display
  PAGE_UNIT_MENU,  // Speed unit selection menu
  PAGE_MODE_MENU   // Measurement mode selection menu (ADC vs COMP)
} ScreenPage;

// Unit display labels and m/s conversion multipliers
static const char * const unitLabel[UNIT_COUNT] = {"km/h", "m/s", "mph"};
static const float unitScale[UNIT_COUNT] = {3.6f, 1.0f, 2.236936f};

// Private UI state variables
static ScreenPage page = PAGE_SPEED;              // Current active LCD page
static SpeedUnit currentUnit = UNIT_KMH;          // Currently selected speed unit
static RadarMode activeMode = MODE_ADC;           // Active radar sensing mode (ADC or COMP)
static RadarMode menuMode = MODE_ADC;             // Highlighted mode option inside Mode menu
static RadarResult lastAdcResult = {0.0f, 0.0f};  // Cached latest ADC FFT measurement
static int hasAdcResult = 0;                      // 1 once at least one ADC FFT frame completed

/*
  @brief  Writes a single 16-character string to the specified LCD row.
  @note   Left-aligns and space-pads to 16 characters to overwrite old text without flicker.
  @param  row   LCD row index (0 for top row, 1 for bottom row).
  @param  text  Null-terminated string to display.
  @retval None
*/
static void printLine(int row, const char *text)
{
  char line[17];                             // 16 visible LCD chars + null terminator
  snprintf(line, sizeof(line), "%-16.16s", text);  // Pad/truncate to exactly 16 chars
  lcd16x2_setCursor(row, 0);                 // Move LCD cursor to start of target row
  lcd16x2_printf("%s", line);                // Write full padded row in one pass
}

/*
  @brief  Samples the ADC2 keypad resistor ladder (PA0) and returns a debounced button press.
  @note   Uses a 30 ms debounce delay and triggers once per press without auto-repeat while held.
  @param  None
  @retval Button  Pressed button enum (BTN_RIGHT, BTN_UP, BTN_DOWN, BTN_LEFT), or BTN_NONE.
*/
static Button readButton(void)
{
  static Button lastSample = BTN_NONE;   // Raw button reading from previous scan
  static Button stableBtn = BTN_NONE;    // Last confirmed debounced button state
  static uint32_t changeTimeMs = 0;      // Timestamp (ms) when raw reading last changed
  uint16_t raw;                          // 12-bit ADC2 reading (0..4095)
  Button sample;                         // Decoded button for current scan

  // 1. Perform one single-shot polled ADC2 conversion on PA0
  HAL_ADC_Start(&hadc2);                     // Trigger ADC2 conversion
  HAL_ADC_PollForConversion(&hadc2, 10);     // Wait up to 10 ms for conversion complete
  raw = (uint16_t)HAL_ADC_GetValue(&hadc2);  // Read 12-bit resistor-ladder voltage code
  HAL_ADC_Stop(&hadc2);                      // Stop ADC2 until next 5 ms scan

  // 2. Map 12-bit resistor-ladder thresholds to the corresponding keypad button
  if (raw <= 380)       { sample = BTN_RIGHT; }
  else if (raw <= 1270) { sample = BTN_UP; }
  else if (raw <= 2259) { sample = BTN_DOWN; }
  else if (raw <= 3417) { sample = BTN_LEFT; }
  else                  { sample = BTN_NONE; }

  // 3. Restart debounce timer whenever the raw button reading changes
  if (sample != lastSample)
  {
    lastSample = sample;
    changeTimeMs = HAL_GetTick();
  }

  // 4. Confirm new press only after 30 ms stable reading (one-shot, no hold repeat)
  if (sample != stableBtn && (HAL_GetTick() - changeTimeMs) >= 30)
  {
    stableBtn = sample;
    if (stableBtn != BTN_NONE)
    {
      return stableBtn;  // Emit single press event
    }
  }

  return BTN_NONE;       // No new press event
}

/*
  @brief  Initializes the 16x2 LCD in 4-bit GPIO mode and displays the startup message.
  @param  None
  @retval None
*/
void Display_Init(void)
{
  // 1. Configure LCD RS, EN, and D4..D7 GPIO pins in 4-bit interface mode
  lcd16x2_init_4bits(
      RS_GPIO_Port, RS_Pin,
      EN_GPIO_Port, EN_Pin,
      D4_GPIO_Port, D4_Pin,
      D5_GPIO_Port, D5_Pin,
      D6_GPIO_Port, D6_Pin,
      D7_GPIO_Port, D7_Pin);

  // 2. Clear screen and show initial boot message
  lcd16x2_clear();
  printLine(0, "ADC starting");
}

/*
  @brief  Renders the current UI page (Unit menu, Mode menu, or live Speed/Frequency) to the LCD.
  @note   Displays "Waiting signal" if no valid measurement is available for the active mode.
  @param  None
  @retval None
*/
void Display_Draw(void)
{
  char line[32];  // Scratch buffer for formatted LCD text

  // 1. Unit selection menu page
  if (page == PAGE_UNIT_MENU)
  {
    printLine(0, "Select Unit:");
    sprintf(line, "> %s", unitLabel[currentUnit]);
    printLine(1, line);
    return;
  }

  // 2. Mode selection menu page (ADC FFT vs Comparator)
  if (page == PAGE_MODE_MENU)
  {
    printLine(0, "Select Mode:");
    if (menuMode == MODE_COMP)
    {
      printLine(1, "> COMP");
    }
    else
    {
      printLine(1, "> ADC");
    }
    return;
  }

  // 3. Speed page: fetch active data from either Comparator or ADC FFT
  RadarResult result = {0.0f, 0.0f};
  int valid = 0;

  if (activeMode == MODE_COMP)
  {
    if (Comp_GetFreq(&result.freqHz) == 1)  // Valid recent edge from TIM2 ISR
    {
      result.speedMps = Proc_FreqToSpeed(result.freqHz);
      valid = 1;
    }
  }
  else if (hasAdcResult == 1)               // Latest ADC FFT result available
  {
    result = lastAdcResult;
    valid = 1;
  }

  // 4. Show waiting prompt if no valid measurement is ready yet
  if (valid == 0)
  {
    printLine(0, "speed :");
    printLine(1, "Waiting signal");
    return;
  }

  // 5. Convert m/s to selected unit and print speed + Doppler frequency
  float speed = result.speedMps * unitScale[currentUnit];  // Scale m/s to km/h, m/s, or mph
  sprintf(line, "Speed :%.2f%s", speed, unitLabel[currentUnit]);
  printLine(0, line);                                      // Top row: formatted speed

  sprintf(line, "f:%.0f Hz", result.freqHz);
  printLine(1, line);                                      // Bottom row: Doppler frequency
}

/*
  @brief  Stores the latest ADC FFT result and refreshes the LCD if viewing ADC speed.
  @param  result  RadarResult containing peak Doppler frequency (Hz) and speed (m/s).
  @retval None
*/
void Display_SetAdcResult(RadarResult result)
{
  lastAdcResult = result;  // Cache latest ADC FFT frequency and speed
  hasAdcResult = 1;        // Mark ADC data as available

  if (activeMode == MODE_ADC && page == PAGE_SPEED)
  {
    Display_Draw();        // Redraw speed screen immediately (skip if user is in a menu)
  }
}

/*
  @brief  Returns the currently active measurement mode.
  @param  None
  @retval RadarMode  Active mode (MODE_ADC or MODE_COMP).
*/
RadarMode Display_GetMode(void)
{
  return activeMode;  // Used by main() to select ADC or Comparator loop branch
}

/*
  @brief  Polls keypad buttons every 5 ms, updates menu/mode state, and refreshes COMP mode every 250 ms.
  @note   Handles switching between ADC and Comparator modes via Comp_Start() and Comp_Stop().
  @param  None
  @retval None
*/
void Display_Update(void)
{
  static uint32_t lastScanMs = 0;         // Timestamp (ms) of last 5 ms button scan
  static uint32_t lastCompRefreshMs = 0;  // Timestamp (ms) of last 250 ms COMP LCD redraw
  uint32_t now = HAL_GetTick();           // Current system uptime in milliseconds

  // 1. Rate-limit keypad scanning to once every 5 ms (200 Hz)
  if ((now - lastScanMs) < 5)
  {
    return;
  }
  lastScanMs = now;

  // 2. Read debounced button press and update UI page/menu state machine
  Button btn = readButton();

  if (btn == BTN_LEFT)  // Toggle Unit menu from Speed page, or exit any open menu
  {
    if (page == PAGE_SPEED)
    {
      page = PAGE_UNIT_MENU;
    }
    else
    {
      page = PAGE_SPEED;
    }
    Display_Draw();
  }
  else if (page == PAGE_UNIT_MENU && (btn == BTN_UP || btn == BTN_DOWN))  // Cycle km/h <-> m/s <-> mph
  {
    if (btn == BTN_UP)
    {
      if (currentUnit == UNIT_KMH) { currentUnit = UNIT_MPH; }
      else                         { currentUnit--; }
    }
    else
    {
      if (currentUnit == UNIT_MPH) { currentUnit = UNIT_KMH; }
      else                         { currentUnit++; }
    }
    Display_Draw();
  }
  else if (page == PAGE_MODE_MENU && (btn == BTN_UP || btn == BTN_DOWN))  // Toggle ADC <-> COMP preview
  {
    if (menuMode == MODE_ADC) { menuMode = MODE_COMP; }
    else                      { menuMode = MODE_ADC; }
    Display_Draw();
  }
  else if (btn == BTN_RIGHT)  // Open Mode menu or confirm newly selected mode
  {
    if (page == PAGE_MODE_MENU)
    {
      page = PAGE_SPEED;
      if (menuMode != activeMode)
      {
        activeMode = menuMode;
        if (activeMode == MODE_COMP)
        {
          Comp_Start();  // Entering COMP mode: start COMP1 and TIM2 CH4 capture
        }
        else
        {
          Comp_Stop();   // Returning to ADC mode: stop COMP1 and TIM2 CH4 interrupts
        }
      }
      Display_Draw();
    }
    else
    {
      page = PAGE_MODE_MENU;  // Enter Mode menu pre-highlighted on current active mode
      menuMode = activeMode;
      Display_Draw();
    }
  }

  // 3. In Comparator mode, refresh live speed display every 250 ms (4 Hz)
  if (activeMode == MODE_COMP && page == PAGE_SPEED && (now - lastCompRefreshMs) >= 250)
  {
    lastCompRefreshMs = now;
    Display_Draw();
  }
}
