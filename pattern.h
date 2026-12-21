//#############################################################################
// pattern.h - plays a duty table on the PWM output
//
// profiles.c builds a table of duty values. This module PLAYS it: every
// 5 ms the PWM hardware raises the "step interrupt", and the interrupt
// function writes the next table value to the PWM.
//
// Why the PWM's own interrupt and not a separate timer?
//   The step interrupt is counted in PWM periods (one per 10 periods), so
//   every pattern step is a whole number of identical pulses. And it comes
//   in the middle of a period, far away from the moment the PWM hardware
//   takes a new duty value. The two can never collide.
//
// Changing settings while the light is on ("live change"):
//   There are TWO table buffers. One is being played. A new table is built
//   in the spare one, and the player switches to it only when the old
//   pattern reaches the end of its cycle. So a half-built table is never
//   played, and the light never glitches in the middle of a pattern.
//#############################################################################

#ifndef PATTERN_H
#define PATTERN_H

#include <stdint.h>
#include <stdbool.h>
#include "settings.h"

// Build option: WHO writes the duty values to the PWM?
//
//   0 = the CPU, in the step interrupt (pattern.c).
//       This is the method the system ships with.
//
//   1 = the DMA controller, with no interrupt per step (pattern_dma.c).
//       A trial build, made only to compare the two methods by
//       measurement. It cannot do the live change at the end of a cycle
//       and it has no per-step measurement log.
//
// Change the number, then rebuild the whole project.
#ifndef PATTERN_USE_DMA
#define PATTERN_USE_DMA     0
#endif

// Information for the diagnostic screen.
typedef struct
{
    bool     playing;           // true while a pattern is being played
    bool     swapPending;       // a new table is waiting for the cycle end
    uint16_t steps;             // steps in one cycle of the pattern playing
    uint16_t ticksPerStep;      // 5 ms interrupts per step (1, 2 or 4)
    uint16_t index;             // next step to be played
    uint32_t stepCount;         // steps played since start-up
    uint32_t cycleCount;        // cycles started since start-up
    uint32_t isrCount;          // step interrupts since start-up
    uint16_t swapAskedAtStep;   // last live change: step where it was asked
    uint32_t swapWaitCounts;    // ...and how long it waited for the cycle
                                // end, in stopwatch counts (5 ns)
    uint16_t swapCount;         // live changes done so far
} Pattern_Info;

// Pattern_init - clear everything and start the 5 ms step interrupt.
// Call after PwmOut_init() and Tick_init().
void Pattern_init(void);

// Pattern_load - build the table for these settings and make it the next
// pattern. If a pattern is playing, the change happens at the end of its
// cycle. If nothing is playing, the new table is ready at once.
// Returns false (and changes nothing) if the settings are not valid.
bool Pattern_load(const Settings *settings);

// Pattern_start - start playing the loaded table from its first step.
// Pattern_stop  - stop playing (the duty stays where it is; use
//                 PwmOut_forceOff() to make the light dark).
void Pattern_start(void);
void Pattern_stop(void);

// Pattern_getInfo - copy the numbers out (call from the main loop).
void Pattern_getInfo(Pattern_Info *info);

#endif // PATTERN_H
