# Machine Status Beacon

Individual project for the BEng Electrical & Electronic Engineering course at the University of Bristol (EEME30001 Embedded Computing Systems).
The system is a real-time controller for a machine status beacon, built on a TI C2000 LaunchPad (F28379D) and written in C.

## Overview
- The LED shows three light patterns: Constant (flash), Triangle (ramp) and Breathing (smooth fade).
- Brightness (25–100 %) and speed (Slow, Medium, Fast) are set from a serial terminal or a push button.
- A 5-state machine (Idle, Config, Run, Diagnostic, Fault) controls the system, driven by timer interrupts and an event queue.
- The 2 kHz PWM is made by hardware, and the chip measures its own output pin with eCAP.
- A self-check spots a dead output and goes to a Fault state within about 0.1 s.
- The CPU sleeps between interrupts, about 99 % of the time.

## My Role
- Designed and wrote all the firmware: state machine, PWM output, pattern tables, diagnostics and fault handling.
- Tested on the board, measured timing and duty, and logged and fixed defects.
- Tried a DMA version and compared it with the CPU version.

## How to Run
Import the project into Code Composer Studio, build and run, then open a serial terminal at 115200 baud.
Full controls and pins are in the [User Guide](docs/user-guide.md).

**Tools:** TI LAUNCHXL-F28379D, C, Code Composer Studio, C2000Ware, ePWM, eCAP, timers, interrupts, DMA, UART
