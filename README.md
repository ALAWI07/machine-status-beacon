# Machine Status Beacon — Real-Time Embedded Controller

Firmware for a **machine status beacon** (the light on top of a machine that shows what it is doing), built on the **TI LAUNCHXL-F28379D** (C2000) board in C.

Built for **EEME30001 Embedded Computing Systems**, University of Bristol (Year 3, 2026).

---

## What it does

The blue LED is the beacon. It plays one of three light patterns, so each machine state looks different at a glance:

| Profile | What you see | Example meaning |
|---|---|---|
| **Constant** | plain on/off flash | "attention" |
| **Triangle** | even ramp up and down | "working" |
| **Breathing** | slow, smooth fade | "standby" |

You can set the **brightness** (25 / 50 / 75 / 100 %) and the **speed** (Slow / Medium / Fast) from a serial terminal or a push button.

## Key features

- **Hardware PWM at 2 kHz** (ePWM1), so the light timing is exact and does not depend on the CPU.
- **5-state finite state machine:** IDLE, CONFIG, RUN, DIAGNOSTIC and FAULT.
- **Interrupt-driven design:** a 1 ms tick and a 5 ms pattern step. Interrupts only post events to a queue. The main loop runs the state machine.
- **Self-measurement:** the eCAP unit measures the real output pin, and the diagnostics screen shows the actual frequency and duty.
- **Self-check and fault detection:** if the light should be on but the pin is dead, the system goes to FAULT within about 0.1 s instead of failing silently.
- **Glitch-free live changes:** two table buffers. New settings start at the end of the current cycle.
- **Perceptually smooth breathing:** lookup table shaped with the CIE 1931 lightness curve (made by `tools/gen_breathing.py`).
- **Low power:** the CPU sleeps between interrupts (about 99 % of the time).
- **DMA experiment:** an optional build where the DMA controller updates the brightness instead of the CPU, for comparison.

## System design

```
HARDWARE        ePWM1 -> 2 kHz pulses on GPIO0 / blue LED
                eCAP1 -> measures the real pulses on the pin

INTERRUPTS      Step (5 ms): measure, self-check, write next duty value
                Tick (1 ms): uptime, button sampling
                -> post events (never change the state)

MAIN LOOP       keys -> event queue -> state machine -> screens -> sleep
```

### States

| State | Light | Red LED |
|---|---|---|
| IDLE | off | slow blink |
| CONFIG | off or playing | fast blink |
| RUN | playing | off |
| DIAG | playing, figures printed | off |
| FAULT | forced off | on |

## Hardware and tools

- **Board:** TI LAUNCHXL-F28379D (CPU1 only)
- **IDE:** Code Composer Studio 12.8.1
- **Library:** C2000Ware 5.02.00.00
- **Compiler:** TI C2000 22.6.1.LTS
- **Peripherals used:** ePWM, eCAP, CPU timers, PIE interrupts, GPIO, SCI (UART), DMA

## How to run

1. In Code Composer Studio: **File > Import > CCS Projects**, and select this folder.
2. Build, then Debug, then Resume.
3. Open a serial terminal at **115200 baud, 8N1**.
4. Press `c` (settings), `g` (start), `d` (diagnostics), `x` (stop).

Full controls, pins and fault codes are in **[docs/user-guide.md](docs/user-guide.md)**.

## Project structure

| File | Job |
|---|---|
| `main.c` | set-up and main loop |
| `fsm.c/.h` | the state machine |
| `events.c/.h` | event queue between interrupts and main loop |
| `pwm_out.c/.h` | 2 kHz PWM output |
| `pwm_meas.c/.h` | measures the real pin with eCAP |
| `pattern.c/.h` | plays the pattern, one step every 5 ms |
| `profiles.c/.h` | builds the Constant, Triangle and Breathing tables |
| `selfcheck.c/.h` | checks the light against what was asked |
| `power.c/.h` | CPU sleep between interrupts |
| `button.c/.h`, `serial.c/.h` | user inputs |
| `ui.c/.h`, `ui_diag.c`, `diag.c/.h` | terminal screens and statistics |
| `pattern_dma.c` | DMA experiment (off by default) |
| `tools/gen_breathing.py` | PC script that made the breathing table |

## Skills shown

Embedded C · real-time systems · finite state machines · interrupts and event queues · PWM and timer peripherals · hardware self-test and fault handling · DMA · low-power design · debugging and testing on real hardware

## Author

**Alawi Ba Alawi**, BEng Electrical and Electronic Engineering, University of Bristol
