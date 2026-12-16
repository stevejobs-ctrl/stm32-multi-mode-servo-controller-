# STM32F411 Multi-Mode Servo Controller

**CMSIS register-level** servo control panel built on the **STM32F411CEUx ("Black Pill")** running at **96 MHz**.  

This project combines a **16x2 character LCD**, **two hardware-debounced push buttons**, an **analog potentiometer**, an **NEC infrared remote decoder**, and an **interrupt-driven UART serial console** into a non-blocking, mutually exclusive four-mode control architecture.

---

## Table of Contents
- [Key Features](#key-features)
- [Hardware Photos](#hardware-photos)
- [Layered Software Architecture](#layered-software-architecture)
- [State Machines & Data Flow](#state-machines--data-flow)
  - [1. LCD Menu & Mode Arbitration State Machine](#1-lcd-menu--mode-arbitration-state-machine)
  - [2. NEC Infrared Protocol & Hold State Machine](#2-nec-infrared-protocol--hold-state-machine)
  - [3. Interrupt-Driven UART Circular Buffer Flow](#3-interrupt-driven-uart-circular-buffer-flow)
- [Hardware Pinout & Wiring](#hardware-pinout--wiring)
- [Control Modes & Command Reference](#control-modes--command-reference)
- [Repository Structure](#repository-structure)
- [Build & Flash Instructions](#build--flash-instructions)

---

## Key Features
- **96 MHz PLL Clock Tree**: Driven by an 8 MHz external HSE crystal (`PLLM=4`, `PLLN=96`, `PLLP=2`) with 3 Flash wait states, instruction/data caches, hardware FPU enabled, and a 1 ms `SysTick` timebase.
- **Safe Mutual-Exclusion Mode Locking**: Separating *Browsing* (`NEXT`) from *Engaging* (`OK`) prevents an uncentered potentiometer, stray IR signal, or serial command from unexpectedly moving the servo while navigating menus.
- **Automatic Sweep Mode**: Timer-checked, non-blocking `0°–180°` sweep driven from the main loop.
- **50 Hz Hardware PWM (`TIM2_CH1`)**: Generates jitter-free `1000–2000 µs` (`0°–180°`) control pulses at `1 µs` timer resolution.
- **Noise-Filtered Analog Control (`ADC1_IN9`)**: Combines 16x hardware oversampling with an Exponential Moving Average (EMA) filter and a `2°` deadband to eliminate servo buzz.
- **Interrupt-Driven NEC IR Decoder (`EXTI9` + `TIM5`)**: Measures falling-to-falling microsecond pulse intervals via a dedicated 32-bit timer (`TIM5`) to decode 32-bit NEC frames, multi-digit angle entry (`0°–180°`), short taps, and continuous long-press sweeps.
- **Non-Blocking UART1 Console (`USART1`)**: Uses 256-byte ISR-safe ring buffers for simultaneous RX/TX without stalling the main control loop.

---

## Hardware Photos


| Perfboard Assembly 
| :---: |
| <img src="docs/images/hardware_layout.jpg" alt="Perfboard Hardware Layout" width="350">

---

## Layered Software Architecture

The firmware is organized into four decoupled layers so low-level peripheral drivers never depend on application UI logic:

<img src="docs/images/diagram-1.png" alt="Software layers" width="350">

---

## State Machines & Data Flow

### 1. LCD Menu & Mode Arbitration State Machine
Two tactile buttons (`PB0 = NEXT`, `PA3 = OK`) control navigation across four modes. Servo actuation is strictly gated behind the `[ON]` active state:

<img src="docs/images/diagram-2.png" alt="Menu and mode state machine" width="350">

---

### 2. NEC Infrared Protocol & Hold State Machine
Every falling edge on `PB9` triggers `EXTI9_5_IRQHandler`, which computes `delta_us = TIM5->CNT - last_edge_us` to classify NEC pulses and distinguish single taps from continuous button holds:

<img src="docs/images/diagram-3.png" alt="NEC IR decoder" width="350">

---

### 3. Interrupt-Driven UART Circular Buffer Flow
Serial communication never blocks the CPU. `USART1_IRQHandler` moves bytes between hardware registers and two 256-byte ring buffers while `main()` parses complete lines asynchronously:

<img src="docs/images/diagram-4.png" alt="UART buffer flow" width="700">

---

## Hardware Pinout & Wiring

### STM32F411CEUx Master Pin Allocation

| STM32 Pin | Peripheral / Mode | Connected Hardware | Electrical Notes |
| :--- | :--- | :--- | :--- |
| **`PA0`** | `TIM2_CH1` (AF1) | Servo PWM Signal | 50 Hz, `1000–2000 µs` pulse |
| **`PA1`** | GPIO Output | 16x2 LCD `RS` (Pin 4) | Register Select |
| **`PA2`** | GPIO Output | 16x2 LCD `EN` (Pin 6) | Enable Strobe (`RW` tied to `GND`) |
| **`PA3`** | GPIO Input (Pull-Up) | `OK` Push Button | Active-low switch to `GND` |
| **`PA4..PA7`** | GPIO Output | 16x2 LCD `D4..D7` (Pins 11–14) | Atomic `BSRR` nibble updates |
| **`PA9`** | `USART1_TX` (AF7) | USB-to-TTL `RXD` | 9600 baud serial transmit |
| **`PA10`** | `USART1_RX` (AF7, Pull-Up) | USB-to-TTL `TXD` | 9600 baud serial receive |
| **`PB0`** | GPIO Input (Pull-Up) | `NEXT` Push Button | Active-low switch to `GND` |
| **`PB1`** | `ADC1_IN9` (Analog) | `B5K` Potentiometer Wiper | **Must use `3.3V` and `GND` on outer pins** |
| **`PB9`** | `EXTI9` (Input, Floating) | `1838` IR Receiver `OUT` | Powered at `3.3V`; `TIM5` 1 µs timebase |

> **Power Domain Note:** Power the **Servo Motor** and **16x2 LCD (`VDD` / backlight)** from an external **`5V`** rail, and power the **Potentiometer** and **`1838` IR Receiver** from the Black Pill's **`3.3V`** regulator. Ensure all **`GND`** rails are tied together.

---

## Control Modes & Command Reference

### Mode 1: `1: MANUAL [ON]` (Potentiometer)
- Reads `PB1` (`ADC1_IN9`) at 50 Hz (`20 ms` interval).
- Applies 16x oversampling + EMA smoothing ($\alpha = 1/8$) and maps `0–4095` counts linearly to `0°–180°`.

### Mode 2: `2: REMOTE [ON]` (NEC IR Remote, `Addr: 0x00`)
- **Multi-Digit Direct Entry**: Press `0–9` to type any exact angle (`0°–180°`). A 3-digit entry (e.g., `1` → `3` → `5`) applies immediately; 1- or 2-digit entries auto-apply after `800 ms`. Values above `180` are rejected with an LCD error.
- **Fine Stepping & Continuous Sweep**: Tap `VOL+` / `VOL-` for `±5°` steps, or hold down for smooth `±3°` continuous sweeping.

| Button | NEC Command Hex | Action in Remote Mode |
| :--- | :---: | :--- |
| **`0` – `9`** | `0x0D`, `0x0C`, `0x18`, `0x5E`, `0x08`, `0x1C`, `0x5A`, `0x42`, `0x52`, `0x4A` | Append digit (`0°–180°`) |
| **`VOL+`** | `0x16` | `+5°` tap / `+3°` continuous hold |
| **`VOL-`** | `0x19` | `-5°` tap / `-3°` continuous hold |

### Mode 3: `3: COMPUTER [ON]` (UART Serial Console @ `9600 8N1`)

| Command | Mode Lock Required | Description |
| :--- | :---: | :--- |
| `SERVO <0-180>` | Yes (`Mode 3 [ON]`) | Moves servo to the specified angle in degrees (e.g., `SERVO 135`) |
| `CENTER` | Yes (`Mode 3 [ON]`) | Moves servo to `90°` (`1500 µs`) |
| `STATUS` | No | Prints active lock state, current angle (`deg`), and pulse width (`µs`) |
| `PING` | No | Responds with `PONG` and live system uptime in milliseconds |
| `HELP` | No | Lists all available serial commands |

### Mode 4: `4: SWEEP [ON]` (Automatic Sweep)
- Sweeps between `0°` and `180°` in `1°` steps every `20 ms` (nominally `3.6 s` per direction, `7.2 s` per cycle).
- Starts from the current angle and keeps the last direction, reversing at either end.
- `OK` or `NEXT` stops the sweep; the servo holds its last angle.
- Speed is set at compile time (`SWEEP_STEP_DEG`, `SWEEP_STEP_INTERVAL_MS`). IR and UART motion commands do not control this mode.

<img src="docs/images/diagram-5.png" alt="Sweep mode" width="350">

---

## Build & Flash Instructions

1. **Import into STM32CubeIDE**:
   - Open STM32CubeIDE and import the project folder (`File -> Open Projects from File System...`).
2. **Verify Compiler Settings** *(pre-configured in `.cproject`)*:
   - **Target MCU**: `STM32F411CEUx` (`-mcpu=cortex-m4 -mfpu=fpv4-sp-d16 -mfloat-abi=hard`)
   - **Preprocessor Defines**: `STM32F411xE`, `PRINTF_DISABLE_SUPPORT_PUTCHAR`
   - **Include Paths**: `../Inc` and your CMSIS core/device header directory
3. **Build & Flash**:
   - Press `Ctrl + B` to compile (`0 errors, 0 warnings`) and flash via **ST-Link V2**.
4. **Connect Serial Terminal (Linux)**:
   ```bash
   picocom -b 9600 /dev/ttyUSB0
   ```
   *(Exit `picocom` with `Ctrl + A` followed by `Ctrl + X`.)*
