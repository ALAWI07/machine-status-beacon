//#############################################################################
// power.h - let the CPU sleep when the main loop has nothing to do
//
// Why this exists:
//   A status beacon sits on a machine all day. Almost all of the real work
//   is done by hardware (the ePWM makes the pulses) and by two short
//   interrupts. The main loop only has work when a key, a button event or a
//   screen line is waiting. Between those moments the CPU would just spin.
//
// How it works:
//   At the end of every main-loop pass the CPU runs the IDLE instruction.
//   In IDLE mode (the reset setting of the low-power register) the CPU
//   clock stops, but the peripherals keep running: the ePWM, eCAP, the
//   timers and the serial port carry on. ANY enabled interrupt wakes the
//   CPU. The 1 ms tick is always on, so the loop runs at least once per
//   millisecond, and no key or event waits longer than about 1 ms.
//
// What it measures:
//   The stopwatch time spent asleep, so the DIAG screen can show what share
//   of the time the CPU is really awake. Key s in DIAG switches sleep on
//   and off, so both can be measured on the same build ("tried both").
//
// Added 7 Dec 2026.
//#############################################################################

#ifndef POWER_H
#define POWER_H

#include <stdint.h>
#include <stdbool.h>

// Power_init - sleep starts switched ON.
void Power_init(void);

// Power_sleep - called at the end of every main-loop pass. Sleeps until the
// next interrupt if sleep is on; returns at once if it is off.
void Power_sleep(void);

// Key s in DIAG.
void Power_toggle(void);
bool Power_isOn(void);

// Awake share since the last Power_clearStats(), in tenths of a percent
// (1000 = always awake). Also gives the length of that window in ms.
uint16_t Power_getAwakeTenths(uint32_t *windowMs);
void     Power_clearStats(void);

#endif // POWER_H
