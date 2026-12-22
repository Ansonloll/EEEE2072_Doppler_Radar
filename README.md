# EEEE2072 – Dual-Mode CW Doppler Radar Speed Detector (Group 21)

**University of Nottingham Malaysia**  
Department of Electrical and Electronic Engineering — Semester 1 2026/2027 (Tasks 1–8)

## Group 21 Members
| Name | Student ID |
| :--- | :--- |
| Ng Anson | 20811747 |
| Victor Tan Chien Wen | 20705307 |
| Tsitsi Valeria Mushawatu | 20601744 |
| Ning Yang Tian | 20799170 |
| Naseem Bin Norul Hisham | 20903585 |

## Repository Contents

- **[`Doppler_Radar/`](Doppler_Radar/)** — Complete STM32CubeIDE project (`STM32L476RG` Nucleo-64, 80 MHz SYSCLK):
  - **Task 3 (`Core/Src/adc.c`, `tim.c`):** 4 kHz hardware-timed `ADC1` (`PC3`) + `TIM3` + `DMA1_Channel1` 1024-sample acquisition
  - **Task 4 (`Core/Src/comparator.c`, `comp.c`, `tim.c`):** Internal `COMP1` (`PB2`, `3/4 VREFINT ≈ 0.91 V`) remapped to 32-bit `TIM2_CH4` (1 MHz reciprocal period capture)
  - **Task 5 (`Core/Src/display.c`, `gpio.c`, `usart.c`):** 4-bit 16×2 LCD Keypad Shield UI (`km/h`, `m/s`, `mph`, mode menu) + `USART2` (115200 bps 8N1)
  - **Task 6 (`Core/Src/processing.c`):** DC removal, Hann window, 1024-point CMSIS-DSP Real FFT (`arm_rfft_fast_f32`), and 10.525 GHz Doppler speed conversion
  - **Tasks 7 & 8 (`Core/Src/main.c`):** Non-blocking dual-mode integration with `ADC2` (`PA0`) keypad switching
- **[`Proteus Simulation/`](Proteus%20Simulation/)** — Proteus 8 schematic and simulation project files for the Task 1 ADC channel (`ADC Circuit.pdsprj`) and Task 2 Comparator channel (`Comparator Circuit.pdsprj`).
- **[`Experiment data/`](Experiment%20data/)** — Raw Tektronix TBS1052B-EDU oscilloscope captures (`.CSV`, `.BMP`, `.SET`) organized by test section and frequency:
  - `3.1/` — Bench safety verification (`0Hz_Idle_DC_Bias`, `342.9Hz_ADC`, `342.9Hz_Comparator`)
  - `3.2/adc/` — ADC channel frequency sweep (`50.0Hz` – `2371.8Hz`)
  - `3.2/comp/` — Comparator channel square-wave sweep (`50.1Hz` – `2371.3Hz`)
