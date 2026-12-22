/*
 * comparator.c
 * Task 4: Measures Doppler square-wave frequency from COMP1 using TIM2 CH4.
 * TIM2 runs at 1 MHz (1 tick = 1 us), so frequency = 1,000,000 / periodTicks.
 */

#include "comparator.h"
#include "comp.h"
#include "tim.h"
#include "stm32l4xx_ll_tim.h"

#define COMP_TIMEOUT_MS  1000  // Signal-loss timeout window (1 s)

// Private state shared between main loop and TIM2 input-capture ISR
static volatile int      compRunning   = 0;     // 1 while comparator capture is active
static volatile float    compFreqHz    = 0.0f;  // Most recently calculated Doppler frequency (Hz)
static volatile uint32_t lastEdgeMs    = 0;     // System tick (ms) of latest valid rising edge
static volatile uint32_t lastRiseTicks = 0;     // TIM2 CCR4 count (us) of previous rising edge
static volatile int      hasFirstRise  = 0;     // 0 before first edge; 1 once reference exists

/*
  @brief  Routes COMP1 digital output internally to TIM2 Channel 4.
  @note   Writes TIM2_OR1 via LL driver; avoids external jumper wires and LCD pin conflicts.
  @param  None
  @retval None
*/
void Comp_Init(void)
{
  LL_TIM_SetRemap(TIM2, LL_TIM_TIM2_TI4_RMP_COMP1);  // Connect COMP1 output internally to TIM2 CH4
}

/*
  @brief  Resets capture state and starts COMP1 and TIM2 CH4 input-capture interrupts.
  @note   Starts COMP1 and sets compRunning before enabling TIM2 interrupts so the first edge is clean.
  @param  None
  @retval None
*/
void Comp_Start(void)
{
  // 1. Clear previous frequency and edge history before arming peripherals
  compFreqHz    = 0.0f;           // Reset stored Doppler frequency
  lastEdgeMs    = HAL_GetTick();  // Initialize timeout reference to current time
  lastRiseTicks = 0;              // Clear previous CCR4 edge timestamp
  hasFirstRise  = 0;              // Wait for first reference edge before computing period

  // 2. Power on COMP1 first, then enable TIM2 CH4 input-capture interrupts
  HAL_COMP_Start(&hcomp1);                    // Enable internal comparator on PB2
  compRunning = 1;                            // Allow TIM2 ISR to process captured edges
  HAL_TIM_IC_Start_IT(&htim2, TIM_CHANNEL_4); // Start 1 MHz TIM2 CH4 rising-edge interrupts
}

/*
  @brief  Stops TIM2 CH4 capture interrupts and powers down COMP1.
  @note   Disables TIM2 interrupts first so no spurious capture fires while COMP1 shuts down.
  @param  None
  @retval None
*/
void Comp_Stop(void)
{
  HAL_TIM_IC_Stop_IT(&htim2, TIM_CHANNEL_4);  // Disable TIM2 CH4 capture interrupts first
  HAL_COMP_Stop(&hcomp1);                     // Power down COMP1 peripheral
  compRunning = 0;                            // Mark comparator capture as inactive
}

/*
  @brief  Reads the latest Doppler frequency if an edge arrived within COMP_TIMEOUT_MS.
  @param  freqHz  Pointer to output float receiving measured frequency in Hz.
  @retval 1 if valid recent frequency is available; 0 if no signal or timed out.
*/
int Comp_GetFreq(float *freqHz)
{
  // 1. Copy volatile globals into local snapshots before checking timeout
  uint32_t edgeMs = lastEdgeMs;  // Snapshot timestamp of latest valid rising edge
  float freq = compFreqHz;       // Snapshot most recently calculated frequency

  // 2. Reject measurement if no valid frequency exists or signal timed out (> 1 s)
  if (freq <= 0.0f || (HAL_GetTick() - edgeMs) > COMP_TIMEOUT_MS)
  {
    return 0;  // Signal absent or stale
  }

  // 3. Return valid frequency to caller
  *freqHz = freq;
  return 1;
}

/*
  @brief  TIM2 Channel 4 rising-edge input-capture ISR callback.
  @note   Computes wave period in microseconds from hardware-latched CCR4 timestamps.
  @param  htim  Pointer to the TIM handle that triggered the capture interrupt.
  @retval None
*/
void HAL_TIM_IC_CaptureCallback(TIM_HandleTypeDef *htim)
{
  // 1. Ignore interrupts from other timers, channels, or while comparator is stopped
  if (htim->Instance != TIM2 || htim->Channel != HAL_TIM_ACTIVE_CHANNEL_4 || compRunning == 0)
  {
    return;
  }

  // 2. Read hardware-latched 32-bit microsecond timestamp from TIM2->CCR4
  uint32_t ticks = HAL_TIM_ReadCapturedValue(htim, TIM_CHANNEL_4);

  // 3. On 2nd and later rising edges, compute period and reciprocal frequency
  if (hasFirstRise == 1)
  {
    uint32_t periodTicks = ticks - lastRiseTicks;  // Unsigned subtraction is rollover-safe
    if (periodTicks > 0)
    {
      compFreqHz = 1000000.0f / (float)periodTicks;  // f = 1 MHz / period_us
      lastEdgeMs = HAL_GetTick();                    // Refresh signal-present timeout timestamp
    }
  }

  // 4. Store current timestamp as reference for the next rising edge
  lastRiseTicks = ticks;  // Save CCR4 value for next period subtraction
  hasFirstRise  = 1;      // First reference edge has now been captured
}
