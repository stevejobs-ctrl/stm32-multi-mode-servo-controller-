# STM32F411 Multi-Mode Servo Controller

A deterministic, bare-metal **CMSIS register-level** servo control panel built on the **STM32F411CEUx ("Black Pill")** running at **96 MHz**.  

Designed without HAL or CubeMX code generation, this project combines a **16x2 character LCD**, **two hardware-debounced push buttons**, an **analog potentiometer**, an **NEC infrared remote decoder**, and an **interrupt-driven UART serial console** into a non-blocking, mutually exclusive three-mode control architecture.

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
- **100% Bare-Metal Register Programming**: Written directly against CMSIS device headers (`stm32f411xe.h`) for complete visibility into peripheral registers, clocks, and NVIC interrupt priorities.
- **96 MHz PLL Clock Tree**: Driven by an 8 MHz external HSE crystal (`PLLM=4`, `PLLN=96`, `PLLP=2`) with 3 Flash wait states, instruction/data caches, hardware FPU enabled, and a 1 ms `SysTick` timebase.
- **Safe Mutual-Exclusion Mode Locking**: Separating *Browsing* (`NEXT`) from *Engaging* (`OK`) prevents an uncentered potentiometer, stray IR signal, or serial command from unexpectedly moving the servo while navigating menus.
- **50 Hz Hardware PWM (`TIM2_CH1`)**: Generates jitter-free `1000–2000 µs` (`0°–180°`) control pulses at `1 µs` timer resolution.
- **Noise-Filtered Analog Control (`ADC1_IN9`)**: Combines 16x hardware oversampling with an Exponential Moving Average (EMA) filter and a `2°` deadband to eliminate servo buzz.
- **Interrupt-Driven NEC IR Decoder (`EXTI9` + `TIM5`)**: Measures falling-to-falling microsecond pulse intervals via a dedicated 32-bit timer (`TIM5`) to decode 32-bit NEC frames, multi-digit angle entry (`0°–180°`), short taps, and continuous long-press sweeps.
- **Non-Blocking UART1 Console (`USART1`)**: Uses 256-byte ISR-safe ring buffers for simultaneous RX/TX without stalling the main control loop.

---

## Hardware Photos

> *Create a `docs/images/` folder in your repository and drop your hardware photos in using the filenames below.*

| Perfboard Assembly | Live Multi-Mode Operation |
| :---: | :---: |
| ![Perfboard Hardware Layout](docs/images/hardware_layout.jpg) | ![Live LCD and Servo Demo](docs/images/live_demo.jpg) |

---

## Layered Software Architecture

The firmware is organized into four decoupled layers so low-level peripheral drivers never depend on application UI logic:

```mermaid
graph TB
    subgraph APP["Application & Coordination Layer"]
        MAIN["<b>main.c</b><br/>UI State Machine, Mode Lock & Multi-Digit IR Accumulator"]
        CMD["<b>cmd_parser.c / .h</b><br/>Serial Command Tokenizer & Validator"]
    end

    subgraph DRV["Peripheral Driver Layer (Bare-Metal CMSIS)"]
        LCD["<b>lcd.c / .h</b><br/>HD44780 4-Bit Driver<br/>(Atomic BSRR Writes)"]
        BTN["<b>button.c / .h</b><br/>40 ms Edge Debouncer<br/>(NEXT & OK)"]
        SERVO["<b>servo.c / .h</b><br/>TIM2_CH1 50 Hz PWM<br/>(1000–2000 µs)"]
        POT["<b>adc_pot.c / .h</b><br/>ADC1_IN9 Reader<br/>(16x Oversample + EMA)"]
        IR["<b>ir_nec.c / .h</b><br/>EXTI9 + TIM5 1 µs<br/>NEC Protocol Decoder"]
        UART["<b>uart.c / .h</b><br/>USART1 ISR Driver<br/>(9600 Baud)"]
    end

    subgraph CORE["Core System & Utility Layer"]
        SYS["<b>systeminit.c / .h</b><br/>96 MHz PLL, FPU & SysTick (millis / delay_us)"]
        PIN["<b>pinset.c / .h</b><br/>Master GPIO, AF & EXTI Routing"]
        CB["<b>circular_buffer.c / .h</b><br/>256-Byte Ring Buffers"]
        PRF["<b>printf.c / .h</b><br/>Marco Paland snprintf"]
    end

    subgraph HW["STM32F411CEUx Silicon & External Hardware"]
        SIL["TIM2 | TIM5 | ADC1 | USART1 | EXTI9 | GPIOA / GPIOB"]
    end

    MAIN --> LCD
    MAIN --> BTN
    MAIN --> SERVO
    MAIN --> POT
    MAIN --> IR
    MAIN --> CMD
    CMD --> UART
    CMD --> SERVO

    LCD --> SYS
    BTN --> SYS
    SERVO --> SYS
    POT --> SYS
    IR --> SYS
    UART --> CB
    UART --> SYS
    CMD --> PRF
    MAIN --> PRF

    DRV --> PIN
    PIN --> SIL
    DRV --> SIL
```

---

## State Machines & Data Flow

### 1. LCD Menu & Mode Arbitration State Machine
Two tactile buttons (`PB0 = NEXT`, `PA3 = OK`) control navigation. Servo actuation is strictly gated behind the `[ON]` active state:

```mermaid
stateDiagram-v2
    [*] --> Splash : Power On / Reset

    Splash : <b>SERVO CONTROLLER</b><br/>Press NEXT -> Menu
    ManualBrowse : <b>1: MANUAL MODE</b><br/>Press OK to Use (Servo Locked)
    ManualActive : <b>1: MANUAL [ON]</b><br/>PB1 Potentiometer Active
    RemoteBrowse : <b>2: REMOTE MODE</b><br/>Press OK to Use (Servo Locked)
    RemoteActive : <b>2: REMOTE [ON]</b><br/>PB9 NEC IR Active
    CompBrowse : <b>3: COMPUTER MODE</b><br/>Press OK to Use (Servo Locked)
    CompActive : <b>3: COMPUTER [ON]</b><br/>PA9/PA10 UART Active

    Splash --> ManualBrowse : NEXT
    Splash --> ManualBrowse : OK

    ManualBrowse --> RemoteBrowse : NEXT
    RemoteBrowse --> CompBrowse : NEXT
    CompBrowse --> Splash : NEXT

    ManualBrowse --> ManualActive : OK
    ManualActive --> ManualBrowse : OK or NEXT

    RemoteBrowse --> RemoteActive : OK
    RemoteActive --> RemoteBrowse : OK or NEXT

    CompBrowse --> CompActive : OK
    CompActive --> CompBrowse : OK or NEXT
```

---

### 2. NEC Infrared Protocol & Hold State Machine
Every falling edge on `PB9` triggers `EXTI9_5_IRQHandler`, which computes `delta_us = TIM5->CNT - last_edge_us` to classify NEC pulses and distinguish single taps from continuous button holds:

```mermaid
stateDiagram-v2
    [*] --> Idle

    Idle : <b>IDLE</b><br/>Waiting for Falling Edge
    CollectBits : <b>COLLECT_32_BITS</b><br/>Bit 0..31 (LSB First)<br/>0: ~1.125 ms | 1: ~2.25 ms
    ActivePress : <b>ACTIVE_PRESS</b><br/>Valid 32-Bit Frame<br/>Fires IR_EVENT_PRESS
    Holding : <b>HOLDING</b><br/>Repeat Count >= 3<br/>Fires IR_EVENT_HOLD

    Idle --> CollectBits : Gap ~13.5 ms (Start Header)
    CollectBits --> CollectBits : Valid Bit Pulse (bit_index < 32)
    CollectBits --> Idle : Invalid Pulse Width (Noise Abort)
    CollectBits --> ActivePress : bit_index == 32 & (cmd ^ cmd_inv == 0xFF)
    CollectBits --> Idle : Checksum Mismatch

    ActivePress --> ActivePress : Gap ~11.25 ms (repeat_count < 3)
    ActivePress --> Holding : Gap ~11.25 ms (repeat_count >= 3)
    Holding --> Holding : Gap ~11.25 ms (Continuous Sweep)

    ActivePress --> Idle : Silence > 160 ms (IR_EVENT_RELEASE)
    Holding --> Idle : Silence > 160 ms (IR_EVENT_RELEASE)
```

---

### 3. Interrupt-Driven UART Circular Buffer Flow
Serial communication never blocks the CPU. `USART1_IRQHandler` moves bytes between hardware registers and two 256-byte ring buffers while `main()` parses complete lines asynchronously:

```mermaid
flowchart LR
    PC["PC Terminal<br/>(picocom / CuteCom<br/>9600 8N1)"]
    ISR["USART1_IRQHandler<br/>(RXNE & TXE)"]
    RXBUF["rx_buf<br/>(256B Ring Buffer)"]
    TXBUF["tx_buf<br/>(256B Ring Buffer)"]
    PARSER["CmdParser_Process()<br/>(Line Assembly & Echo)"]
    SERVO["Servo_SetAngle()<br/>(TIM2->CCR1)"]

    PC -- "TXD -> PA10 (RX)" --> ISR
    ISR -- "CB_Push()" --> RXBUF
    RXBUF -- "UART1_ReadByte()" --> PARSER
    PARSER -- "If Mode 3 [ON]" --> SERVO
    PARSER -- "UART1_SendString()" --> TXBUF
    TXBUF -- "CB_Pop() on TXE" --> ISR
    ISR -- "PA9 (TX) -> RXD" --> PC
```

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
- **Multi-Digit Direct Entry**: Press `0–9` to type any exact angle (`0°–180°`). A 3-digit entry (e.g., `1` → `3` → `5`) applies immediately; 1- or 2-digit entries auto-apply after `800 ms`.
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

---

## Repository Structure

```text
stm32-multimode-servo-controller/
├── Inc/
│   ├── adc_pot.h           # ADC1_IN9 potentiometer driver header
│   ├── button.h            # Multi-button debouncer header
│   ├── circular_buffer.h   # Lock-free ring buffer header
│   ├── cmd_parser.h        # UART command interpreter header
│   ├── ir_nec.h            # NEC IR protocol decoder & key map
│   ├── lcd.h               # 4-bit HD44780 LCD driver header
│   ├── pinset.h            # Master GPIO & EXTI configuration header
│   ├── printf.h            # Lightweight embedded snprintf header
│   ├── servo.h             # TIM2_CH1 50 Hz PWM driver header
│   ├── systeminit.h        # 96 MHz clock tree & SysTick header
│   └── uart.h              # Interrupt-driven USART1 header
├── Src/
│   ├── adc_pot.c
│   ├── button.c
│   ├── circular_buffer.c
│   ├── cmd_parser.c
│   ├── ir_nec.c
│   ├── lcd.c
│   ├── main.c              # UI state machine & control coordinator
│   ├── pinset.c
│   ├── printf.c
│   ├── servo.c
│   ├── syscalls.c
│   ├── sysmem.c
│   ├── systeminit.c
│   └── uart.c
├── Startup/
│   └── startup_stm32f411ceux.s
├── docs/
│   └── images/             # Hardware & live operation photos
├── .gitignore
└── README.md
```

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
