//#############################################################################
// selfcheck.c - the beacon checks its own light (see selfcheck.h)
//#############################################################################

#include "selfcheck.h"
#include "pwm_out.h"
#include "tick.h"
#include "events.h"
#include "fsm.h"
#include "critical.h"

// Written by the step interrupt; read by the main loop with interrupts off.
static volatile uint16_t s_badRun;          // bad samples in a row now
static volatile uint32_t s_firstBadStamp;   // stopwatch at the first of them
static volatile bool     s_latched;         // fault already raised
static volatile SelfCheck_Stats s_stats;

void SelfCheck_reset(void)
{
    bool wasOff = Critical_enter();

    s_badRun  = 0U;
    s_latched = false;

    Critical_exit(wasOff);
}

// measuredCounts - turn one eCAP sample into ePWM counts, the same unit as
// the asked duty. Same rule as the one-cycle log (diag.c):
//   pulses seen  -> high time / 4  (1 ePWM count = 2 x 5 ns stopwatch counts,
//                   and the pin is high for 2 x CMPA ePWM counts: up and down)
//   no pulses    -> the pin is stuck: 0 % if low, 100 % if high
static uint16_t measuredCounts(const PwmMeas_Raw *raw)
{
    uint32_t high;

    if(raw->edgesSeen)
    {
        high = (raw->highCounts + 2UL) / 4UL;
        return (high > 0xFFFFUL) ? 0xFFFFU : (uint16_t)high;
    }
    else if(raw->pinLevel != 0U)
    {
        return PWM_OUT_PERIOD_COUNTS;
    }
    else
    {
        return 0U;
    }
}

// SelfCheck_onSample - runs inside the step interrupt: keep it short.
void SelfCheck_onSample(uint16_t askedCounts, const PwmMeas_Raw *raw,
                        uint32_t stamp)
{
    uint16_t measured;
    uint16_t diff;

    if(s_latched)
    {
        return;     // already reported; wait for the next start
    }

    measured = measuredCounts(raw);
    diff = (measured > askedCounts) ? (measured - askedCounts)
                                    : (askedCounts - measured);

    if(diff <= SELFCHECK_TOLERANCE_COUNTS)
    {
        // Good sample. Remember the longest bad run that was forgiven:
        // it shows how close normal running gets to a false alarm.
        if(s_badRun > s_stats.longestBadRun)
        {
            s_stats.longestBadRun = s_badRun;
        }
        s_badRun = 0U;
        return;
    }

    // Bad sample.
    if(s_badRun == 0U)
    {
        s_firstBadStamp = stamp;
    }
    s_badRun++;

    if(s_badRun >= SELFCHECK_BAD_LIMIT)
    {
        s_latched = true;
        s_stats.lastDetectCounts = Tick_elapsed(s_firstBadStamp, stamp);
        if(s_stats.caughtCount < 0xFFFFU)
        {
            s_stats.caughtCount++;
        }

        // The state machine does the rest (FAULT: light forced off, red LED
        // on). If the queue were full this post would be lost, but then the
        // main loop raises the queue-overflow fault instead: FAULT either way.
        (void)Events_post(EVT_FAULT, (uint16_t)FAULT_OUTPUT_CHECK);
    }
}

void SelfCheck_breakOutputForTest(void)
{
    PwmOut_forceOff();      // the state machine is NOT told
}

// SelfCheck_getStats - one consistent copy.
void SelfCheck_getStats(SelfCheck_Stats *stats)
{
    bool wasOff = Critical_enter();

    stats->caughtCount      = s_stats.caughtCount;
    stats->lastDetectCounts = s_stats.lastDetectCounts;
    stats->longestBadRun    = s_stats.longestBadRun;

    Critical_exit(wasOff);
}

void SelfCheck_clearStats(void)
{
    bool wasOff = Critical_enter();

    s_stats.caughtCount      = 0U;
    s_stats.lastDetectCounts = 0UL;
    s_stats.longestBadRun    = 0U;

    Critical_exit(wasOff);
}

// End of file
