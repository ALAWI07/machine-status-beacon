//#############################################################################
// diag.h - the system measuring itself
//
// This module collects numbers while the system runs, so that the
// diagnostic screen can show real, measured values:
//
//   - the step interrupt: how late it starts and how long it runs
//   - the PWM on the pin: frequency, duty, and the peak duty seen
//   - the pattern: measured time of one full cycle
//   - the main loop: its longest pass (shows how long printing blocks it)
//   - a log of one whole cycle: asked-for duty and measured duty per step
//   - a safe-off test: how fast the pin goes low when forced off
//
// The "note" functions are called from interrupts and must stay short.
// Everything else is called from the main loop.
//#############################################################################

#ifndef DIAG_H
#define DIAG_H

#include <stdint.h>
#include <stdbool.h>
#include "pwm_meas.h"
#include "profiles.h"

// Diag_runSafeOffTest() returns this if the pin never went high to start
// the test (for example the duty is 0 %).
#define DIAG_TEST_NOT_RUN       0xFFFFFFFFUL

// Diag_runSafeOffTest() returns this if the pin did not go low in time.
#define DIAG_TEST_TIMED_OUT     0xFFFFFFFEUL

// One consistent copy of the numbers.
// Times: "Counts" from the stopwatch are 5 ns each. "PwmCounts" are 10 ns.
typedef struct
{
    uint16_t    isrLateLastPwmCounts;   // step interrupt: how late it began
    uint16_t    isrLateMaxPwmCounts;
    uint16_t    isrRunLastCounts;       // step interrupt: how long it ran
    uint16_t    isrRunMaxCounts;
    uint32_t    cycleCounts;            // last full pattern cycle
    uint32_t    loopMaxCounts;          // longest main-loop pass
    PwmMeas_Raw lastRaw;                // newest PWM sample
    uint32_t    peakHighCounts;         // longest high time seen
    bool        fullOnSeen;             // pin was steady high (100 % duty)
    uint32_t    safeOffCounts;          // last safe-off test result
    uint32_t    buttonResponseMaxMs;    // slowest answer to a button press
} Diag_Snapshot;

// --- called from the main loop -------------------------------------------
void Diag_init(void);
void Diag_clear(void);                          // zero the statistics
void Diag_getSnapshot(Diag_Snapshot *snapshot);
void Diag_noteLoopPass(void);                   // once per main-loop pass
void Diag_noteButtonResponse(uint32_t milliseconds);

// Diag_runSafeOffTest - force the output off and time how long the pin
// takes to go low. Returns stopwatch counts (5 ns), or one of the two
// DIAG_TEST_ values above. The output is left forced off.
uint32_t Diag_runSafeOffTest(void);

// The one-cycle log.
//   Diag_startLog()  - start a recording at the next cycle start.
//   When it is full, the event EVT_LOG_DONE is posted.
//   Diag_getLogLength() / Diag_getLogEntry() - read it out.
// Both values of an entry are in ePWM counts (0 .. 25 000 = 0 .. 100 %).
void     Diag_startLog(void);
uint16_t Diag_getLogLength(void);
void     Diag_getLogEntry(uint16_t i, uint16_t *asked, uint16_t *measured);

// --- called from interrupts ----------------------------------------------
void Diag_noteStepIsr(uint16_t latePwmCounts, uint32_t runCounts);
void Diag_noteSample(const PwmMeas_Raw *raw);
void Diag_noteCycleStart(uint32_t stamp);
void Diag_forgetCycleStart(void);   // pattern stopped/restarted (D-2 fix)
void Diag_noteStepEnd(uint16_t index, uint16_t stepsInCycle,
                      uint16_t askedCounts, const PwmMeas_Raw *raw);

#endif // DIAG_H
