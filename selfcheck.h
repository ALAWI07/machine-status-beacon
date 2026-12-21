//#############################################################################
// selfcheck.h - the beacon checks its own light
//
// Why this exists:
//   A warning beacon must never fail silently. If the light should be on but
//   the pin is dead (or shows the wrong brightness), the system must notice
//   by itself and go to FAULT.
//
// How it works:
//   Every 5 ms the step interrupt already measures the real pin with eCAP.
//   The self-check compares that measurement with the duty that was asked
//   for. If they differ by more than SELFCHECK_TOLERANCE_COUNTS for
//   SELFCHECK_BAD_LIMIT samples IN A ROW, it posts a FAULT event
//   (FAULT_OUTPUT_CHECK). One good sample starts the count again, so a
//   single odd reading (for example the one PWM period of lag after a duty
//   change) cannot cause a false alarm.
//
// How it is tested:
//   Key # (in RUN or DIAG) breaks the output on purpose: it forces the pin
//   low WITHOUT telling the state machine, like a broken driver would. The
//   self-check should then raise the fault by itself. The DIAG screen shows
//   how long it took to notice.
//
// Added 5 Dec 2026. CPU pattern method only (pattern.c); the DMA trial
// (pattern_dma.c) does not call it.
//#############################################################################

#ifndef SELFCHECK_H
#define SELFCHECK_H

#include <stdint.h>
#include <stdbool.h>
#include "pwm_meas.h"

// Allowed difference between asked and measured duty: 5 % of the period
// (25000 / 20 = 1250 ePWM counts).
#define SELFCHECK_TOLERANCE_COUNTS  1250U

// Bad samples in a row before the fault: 20 x 5 ms = 100 ms.
#define SELFCHECK_BAD_LIMIT         20U

// Numbers for the DIAG screen.
typedef struct
{
    uint16_t caughtCount;       // how many times the check raised the fault
    uint32_t lastDetectCounts;  // first bad sample -> fault, stopwatch counts
    uint16_t longestBadRun;     // longest run of bad samples that did NOT
                                // reach the limit (shows the safety margin)
} SelfCheck_Stats;

// SelfCheck_reset - forget the bad-sample count and re-arm the check.
// Called when the pattern (re)starts.
void SelfCheck_reset(void);

// SelfCheck_onSample - called by the step interrupt every 5 ms while a
// pattern is playing. askedCounts = duty on the pin during this sample.
// "stamp" = stopwatch value at the start of the interrupt.
void SelfCheck_onSample(uint16_t askedCounts, const PwmMeas_Raw *raw,
                        uint32_t stamp);

// SelfCheck_breakOutputForTest - key #: force the pin low behind the state
// machine's back, so the check has something to catch.
void SelfCheck_breakOutputForTest(void);

// Statistics.
void SelfCheck_getStats(SelfCheck_Stats *stats);
void SelfCheck_clearStats(void);

#endif // SELFCHECK_H
