/*
 * processing.c
 * Task 6: ADC signal processing (Hann window, 1024-pt CMSIS-DSP FFT, speed calc).
 */

#include "processing.h"
#include "adc.h"
#include "arm_math.h"

#define PI_F            3.14159265f                   // Single-precision pi constant
#define SPEED_OF_LIGHT  299792458.0f                  // Electromagnetic wave speed (m/s)
#define FFT_BIN_COUNT   ((ADC_SAMPLE_COUNT / 2) - 1)  // Positive bins 1..511 (excludes DC & Nyquist)

// Static CMSIS-DSP handle and working buffers (~10.02 KB total in SRAM)
static arm_rfft_fast_instance_f32 fftInst;                  // 1024-pt real FFT descriptor
static float                      fftIn[ADC_SAMPLE_COUNT];  // DC-removed, Hann-windowed input
static float                      fftOut[ADC_SAMPLE_COUNT]; // Packed RFFT complex spectrum
static float                      fftMag[FFT_BIN_COUNT];    // Single-sided magnitudes (bins 1..511)

/*
  @brief  Initializes the 1024-point CMSIS-DSP Real FFT instance.
  @note   Binds internal 512-point radix-8 CFFT and real-split twiddle tables once at startup.
  @param  None
  @retval None
*/
void Proc_Init(void)
{
  // Configure CMSIS-DSP fast real FFT structure for N = 1024 samples
  arm_rfft_fast_init_f32(&fftInst, ADC_SAMPLE_COUNT);
}

/*
  @brief  Converts Doppler beat frequency (Hz) to radial speed (m/s).
  @note   Implements v = (fd * c) / (2 * f0); shared by both ADC and Comparator modes.
  @param  freqHz  Detected Doppler beat frequency in Hz.
  @retval Radial target speed in m/s (0.0f if freqHz <= 0).
*/
float Proc_FreqToSpeed(float freqHz)
{
  if (freqHz <= 0.0f)  // Guard against zero or invalid frequency
  {
    return 0.0f;
  }

  return (freqHz * SPEED_OF_LIGHT) / (2.0f * RADAR_FREQ_HZ);  // Doppler equation: v = (fd * c) / (2 * f0)
}

/*
  @brief  Extracts dominant Doppler frequency and speed from a 1024-sample ADC frame.
  @note   Applies DC removal, Hann windowing, 1024-pt RFFT, magnitude calc, and peak search.
  @param  samples  Pointer to 1024-element 12-bit unsigned ADC buffer.
  @retval RadarResult containing peak frequency (Hz) and radial velocity (m/s).
*/
RadarResult Proc_RunFFT(const uint16_t *samples)
{
  RadarResult result = {0.0f, 0.0f};
  float mean = 0.0f;

  // 1. Find DC offset (average of all 1024 ADC samples)
  for (int i = 0; i < ADC_SAMPLE_COUNT; i++)
  {
    mean += (float)samples[i];
  }
  mean /= ADC_SAMPLE_COUNT;

  // 2. Remove DC offset and apply Hann window: sin^2(pi * i / (N - 1))
  for (int i = 0; i < ADC_SAMPLE_COUNT; i++)
  {
    float phase = PI_F * i / (ADC_SAMPLE_COUNT - 1);
    float win = arm_sin_f32(phase);
    fftIn[i] = ((float)samples[i] - mean) * win * win;
  }

  // 3. Run 1024-point real FFT (forward transform: ifftFlag = 0)
  arm_rfft_fast_f32(&fftInst, fftIn, fftOut, 0);

  // 4. Compute magnitudes for bins 1..511 (skip packed DC/Nyquist at fftOut[0..1])
  arm_cmplx_mag_f32(&fftOut[2], fftMag, FFT_BIN_COUNT);

  // 5. Find the strongest frequency bin index
  int peakIdx = 0;
  for (int i = 1; i < FFT_BIN_COUNT; i++)
  {
    if (fftMag[i] > fftMag[peakIdx])
    {
      peakIdx = i;
    }
  }

  // 6. Convert peak bin to Hz and speed in m/s (bin 1 is stored at fftMag[0])
  int peakBin = peakIdx + 1;
  result.freqHz = (float)peakBin * ADC_SAMPLE_RATE_HZ / ADC_SAMPLE_COUNT;
  result.speedMps = Proc_FreqToSpeed(result.freqHz);
  return result;
}
