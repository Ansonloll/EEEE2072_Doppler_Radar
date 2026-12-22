/*
 * processing.h
 * Task 6: ADC signal processing (FFT peak detection and Doppler speed formula).
 */

#ifndef PROCESSING_H
#define PROCESSING_H

#include <stdint.h>

#define RADAR_FREQ_HZ   10.525e9f  // HB100 microwave carrier frequency (10.525 GHz)

// Output container holding detected Doppler frequency and radial target speed
typedef struct
{
  float freqHz;    // Dominant Doppler beat frequency (Hz)
  float speedMps;  // Calculated radial velocity (m/s)
} RadarResult;

void        Proc_Init(void);                         // Initialize 1024-pt CMSIS-DSP Real FFT instance
float       Proc_FreqToSpeed(float freqHz);          // Convert Doppler frequency (Hz) to speed (m/s)
RadarResult Proc_RunFFT(const uint16_t *samples);    // Run Hann window + 1024-pt FFT + peak search

#endif
