/*
 * comparator.h
 * Task 4: Comparator (COMP1) and TIM2 input-capture frequency measurement.
 */

#ifndef COMPARATOR_H
#define COMPARATOR_H

void Comp_Init(void);            // Remap COMP1 output internally to TIM2 CH4
void Comp_Start(void);           // Reset edge state and start COMP1 + TIM2 CH4 interrupts
void Comp_Stop(void);            // Stop TIM2 CH4 interrupts and power down COMP1
int Comp_GetFreq(float *freqHz); // Read latest frequency (returns 1 if valid, 0 if timed out)

#endif
