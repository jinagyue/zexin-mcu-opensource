# GEMINI.md

## Project Overview
This project is a **Digital Power Supply Controller** for a Buck converter (DC-DC step-down) based on the **STM32F103C6** microcontroller (Cortex-M3). It implements a closed-loop PID control algorithm to regulate output voltage, featuring soft-start and multiple fault protection mechanisms.

### Key Hardware Components
- **MCU:** STM32F103C6 (32KB Flash, 10KB RAM).
- **USB PD Controller:** STUSB4710A (interfaced via bit-banged I2C).
- **Power Stage:** Buck converter with IR2101 half-bridge driver, controlled by complementary PWM from TIM1.
- **Feedback:** Dual-channel ADC sampling for output voltage (Vout) and output current (Iout).

### Software Architecture
The project follows the standard STM32 firmware structure:
- **Application Layer (`USER/`):** Entry point (`main.c`), system initialization, and main loop for telemetry.
- **Hardware/Control Layer (`HARDWARE/`):**
    - `core/`: Core control logic, state machine, filtering, and protection logic.
    - `pid/`: Incremental PID controller implementation.
    - `PWM/`: TIM1 configuration for 100kHz complementary PWM with dead-time.
    - `adc/`: ADC1+DMA configuration for continuous sampling.
    - `stusb4710/` & `soft_i2c/`: Driver for the USB PD controller.
    - `timer/`: TIM2 (5ms) for state machine and TIM3 (40us/25kHz) for PID control.
- **System Layer (`SYSTEM/`):** Utility functions for delays, GPIO bit-banding, and USART communication.

## Building and Running

### Development Environment
- **IDE:** Keil MDK uVision 5.
- **Compiler:** ARMCC V5.06 (build 300).
- **Library:** STM32F10x Standard Peripheral Library V3.5.0.

### Build Instructions
1. Open the project file `USER/Template.uvprojx` in Keil MDK.
2. **Build:** Press `F7` or select `Project -> Build Target`.
3. **Download:** Connect your debugger (e.g., J-Link, ST-LINK) and press `F8` or `Project -> Download`.
4. **Debug:** Press `Ctrl+F5` to start a debugging session.

*Note: The project is configured to output the HEX file to the `OBJ/` directory.*

## Development Conventions

### Coding Style & Standards
- **Language:** C with STM32 Standard Peripheral Library.
- **Comments:** Most comments are in Chinese (GB2312/GBK encoding). When editing, maintain the existing commenting style.
- **GPIO Access:** Uses Alientek-style bit-banding macros (e.g., `PAout(n)`, `PAin(n)`) defined in `sys.h`.

### Control Logic
- **PID Loop:** Runs at 25kHz, triggered by TIM3. It updates the PWM duty cycle based on the difference between `Vref` and sampled `Vout`.
- **State Machine:**
    - `Init`: System initialization.
    - `Wait`: 1s delay for sensor calibration (current offset).
    - `Rise`: Soft-start phase, gradually increasing the target voltage.
    - `Run`: Normal regulation mode.
    - `Err`: Fault state (shutdown) triggered by protections.
- **Protections:**
    - **Short Circuit:** `Iout > 5A` AND `Vout < 3V`.
    - **Over-Current (OCP):** `Iout > 3A` for >50ms.
    - **Over-Voltage (OVP):** `Vout > 32V` for >10ms.

### Communication
- **USART1:** 9600 bps, 8N1. Used for printing real-time voltage, current, and status information.

## Key Files
- `USER/main.c`: Application entry point and telemetry loop.
- `HARDWARE/core/core.c`: Implementation of the Buck state machine and protection logic.
- `HARDWARE/pid/pid.c`: PID algorithm implementation.
- `HARDWARE/stusb4710/stusb4710.c`: STUSB4710A driver.
- `HARDWARE/timer/timer.c`: Interrupt handlers for control timing.
