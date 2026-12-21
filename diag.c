//#############################################################################
// diag.c - the system measuring itself (see diag.h)
//#############################################################################

#include "driverlib.h"
#include "device.h"
#include "diag.h"
#include "pwm_out.h"
#include "tick.h"
#include "events.h"
#include "critical.h"

// The safe-off test gives up after 2 ms (400 000 stopwatch counts).
#define TEST_TIMEOUT_COUNTS     400000UL

// States of the one-cycle log.
typedef enum
{
    LOG_IDLE    = 0,    // nothing recorded, or the last recording is done
    LOG_ARMED   = 1,    // waiting for step 0 of the next cycle
    LOG_RUNNING = 2     // recording
} LogState;

// Statistics. Written by interrupts, copied out by Diag_getSnapshot().
static volatile Diag_Snapshot s_stats;

static volatile bool     s_haveCycleStamp;  // seen one cycle start already?
static volatile uint32_t s_cycleStamp;      // stopwatch at last cycle start

static uint32_t          s_loopStamp;       // main loop only

// The one-cycle log.
static volatile LogState s_logState;
static volatile uint16_t s_logLength;
static uint16_t          s_logAsked[PROFILES_MAX_STEPS];
static uint16_t          s_logMeasured[PROFILES_MAX_STEPS];

void Diag_init(void)
{
    s_logState  = LOG_IDLE;
    s_logLength = 0U;
    s_loopStamp = Tick_stamp();

    Diag_clear();
}

void Diag_clear(void)
{
    bool wasOff = Critical_enter();

    s_stats.isrLateLastPwmCounts = 0U;
    s_stats.isrLateMaxPwmCounts  = 0U;
    s_stats.isrRunLastCounts     = 0U;
    s_stats.isrRunMaxCounts      = 0U;
    s_stats.cycleCounts          = 0UL;
    s_stats.loopMaxCounts        = 0UL;
    s_stats.lastRaw.edgesSeen    = false;
    s_stats.lastRaw.highCounts   = 0UL;
    s_stats.lastRaw.lowCounts    = 0UL;
    s_stats.lastRaw.pinLevel     = 0U;
    s_stats.peakHighCounts       = 0UL;
    s_stats.fullOnSeen           = false;
    s_stats.safeOffCounts        = DIAG_TEST_NOT_RUN;
    s_stats.buttonResponseMaxMs  = 0UL;

    s_haveCycleStamp = false;
    s_cycleStamp     = 0UL;

    Critical_exit(wasOff);

    Tick_clearLongestIsr();
}

// Diag_getSnapshot - copy everything with interrupts off, so the copy is
// one consistent picture and not half old, half new.
void Diag_getSnapshot(Diag_Snapshot *snapshot)
{
    bool wasOff = Critical_enter();

    snapshot->isrLateLastPwmCounts = s_stats.isrLateLastPwmCounts;
    snapshot->isrLateMaxPwmCounts  = s_stats.isrLateMaxPwmCounts;
    snapshot->isrRunLastCounts     = s_stats.isrRunLastCounts;
    snapshot->isrRunMaxCounts      = s_stats.isrRunMaxCounts;
    snapshot->cycleCounts          = s_stats.cycleCounts;
    snapshot->loopMaxCounts        = s_stats.loopMaxCounts;
    snapshot->lastRaw.edgesSeen    = s_stats.lastRaw.edgesSeen;
    snapshot->lastRaw.highCounts   = s_stats.lastRaw.highCounts;
    snapshot->lastRaw.lowCounts    = s_stats.lastRaw.lowCounts;
    snapshot->lastRaw.pinLevel     = s_stats.lastRaw.pinLevel;
    snapshot->peakHighCounts       = s_stats.peakHighCounts;
    snapshot->fullOnSeen           = s_stats.fullOnSeen;
    snapshot->safeOffCounts        = s_stats.safeOffCounts;
    snapshot->buttonResponseMaxMs  = s_stats.buttonResponseMaxMs;

    Critical_exit(wasOff);
}

// Diag_noteLoopPass - called once per pass of the main loop. Remembers the
// longest time between two calls.
void Diag_noteLoopPass(void)
{
    uint32_t now;
    uint32_t pass;
    bool     wasOff;

    now  = Tick_stamp();
    pass = Tick_elapsed(s_loopStamp, now);
    s_loopStamp = now;

    wasOff = Critical_enter();
    if(pass > s_stats.loopMaxCounts)
    {
        s_stats.loopMaxCounts = pass;
    }
    Critical_exit(wasOff);
}

void Diag_noteButtonResponse(uint32_t milliseconds)
{
    bool wasOff = Critical_enter();

    if(milliseconds > s_stats.buttonResponseMaxMs)
    {
        s_stats.buttonResponseMaxMs = milliseconds;
    }

    Critical_exit(wasOff);
}

uint32_t Diag_runSafeOffTest(void)
{
    uint32_t start;
    uint32_t result = DIAG_TEST_NOT_RUN;
    bool     wasOff;

    // First wait for the pin to be HIGH. Forcing it off while it is already
    // low would prove nothing.
    start = Tick_stamp();
    while((PwmOut_readPin() == 0U) &&
          (Tick_elapsed(start, Tick_stamp()) < TEST_TIMEOUT_COUNTS))
    {
        // wait
    }

    if(PwmOut_readPin() != 0U)
    {
        // Interrupts off, so nothing else can add time to the measurement.
        // This section lasts well under a microsecond.
        wasOff = Critical_enter();

        start = Tick_stamp();
        PwmOut_forceOff();
        while((PwmOut_readPin() != 0U) &&
              (Tick_elapsed(start, Tick_stamp()) < TEST_TIMEOUT_COUNTS))
        {
            // wait for the pin to go low
        }
        result = Tick_elapsed(start, Tick_stamp());

        Critical_exit(wasOff);

        if(result >= TEST_TIMEOUT_COUNTS)
        {
            result = DIAG_TEST_TIMED_OUT;
        }
    }
    else
    {
        // The pin never went high (duty 0 %, or already forced off).
        // Still leave the output forced off, as promised.
        PwmOut_forceOff();
    }

    wasOff = Critical_enter();
    s_stats.safeOffCounts = result;
    Critical_exit(wasOff);

    return result;
}

void Diag_startLog(void)
{
    bool wasOff = Critical_enter();

    s_logLength = 0U;
    s_logState  = LOG_ARMED;

    Critical_exit(wasOff);
}

uint16_t Diag_getLogLength(void)
{
    uint16_t length = 0U;

    if(s_logState == LOG_IDLE)
    {
        length = s_logLength;
    }

    return length;
}

void Diag_getLogEntry(uint16_t i, uint16_t *asked, uint16_t *measured)
{
    if(i < PROFILES_MAX_STEPS)
    {
        *asked    = s_logAsked[i];
        *measured = s_logMeasured[i];
    }
    else
    {
        *asked    = 0U;
        *measured = 0U;
    }
}

// Diag_noteStepIsr - from the step interrupt, at its very end.
void Diag_noteStepIsr(uint16_t latePwmCounts, uint32_t runCounts)
{
    uint16_t run;

    run = (runCounts > 0xFFFFUL) ? 0xFFFFU : (uint16_t)runCounts;

    s_stats.isrLateLastPwmCounts = latePwmCounts;
    if(latePwmCounts > s_stats.isrLateMaxPwmCounts)
    {
        s_stats.isrLateMaxPwmCounts = latePwmCounts;
    }

    s_stats.isrRunLastCounts = run;
    if(run > s_stats.isrRunMaxCounts)
    {
        s_stats.isrRunMaxCounts = run;
    }
}

// Diag_noteSample - from the step interrupt, every 5 ms.
void Diag_noteSample(const PwmMeas_Raw *raw)
{
    s_stats.lastRaw.edgesSeen  = raw->edgesSeen;
    s_stats.lastRaw.highCounts = raw->highCounts;
    s_stats.lastRaw.lowCounts  = raw->lowCounts;
    s_stats.lastRaw.pinLevel   = raw->pinLevel;

    if(raw->edgesSeen)
    {
        if(raw->highCounts > s_stats.peakHighCounts)
        {
            s_stats.peakHighCounts = raw->highCounts;
        }
    }
    else if(raw->pinLevel != 0U)
    {
        // No edges and the pin is high: the output is fully on.
        s_stats.fullOnSeen = true;
    }
    else
    {
        // No edges and the pin is low: the output is off.
    }
}

// Diag_noteCycleStart - from the step interrupt, when step 0 is played.
void Diag_noteCycleStart(uint32_t stamp)
{
    if(s_haveCycleStamp)
    {
        s_stats.cycleCounts = Tick_elapsed(s_cycleStamp, stamp);
    }

    s_cycleStamp     = stamp;
    s_haveCycleStamp = true;
}

// Diag_forgetCycleStart - called when the pattern is (re)started. Without
// this, the first cycle after a restart was timed from the last cycle
// start BEFORE the stop, so the time spent in Idle was counted as part of
// the cycle (seen on the board: 14985 ms instead of 4000 ms). Fix for
// defect D-2, 5 Dec 2026.
void Diag_forgetCycleStart(void)
{
    bool wasOff = Critical_enter();

    s_haveCycleStamp = false;

    Critical_exit(wasOff);
}

// Diag_noteStepEnd - from the step interrupt, when a pattern step has
// finished. "raw" holds the pulses measured at the end of that step.
void Diag_noteStepEnd(uint16_t index, uint16_t stepsInCycle,
                      uint16_t askedCounts, const PwmMeas_Raw *raw)
{
    uint16_t measured;
    uint32_t high;

    // A recording starts with step 0, so that it holds one whole cycle.
    if((s_logState == LOG_ARMED) && (index == 0U))
    {
        s_logLength = 0U;
        s_logState  = LOG_RUNNING;
    }

    if(s_logState == LOG_RUNNING)
    {
        // Turn the measured high time into the same unit as the asked
        // value. Duty = asked / period, and the pin is high for
        // 2 x asked ePWM counts = 4 x asked stopwatch counts.
        // So measured (in ePWM counts) = high time / 4, rounded.
        if(raw->edgesSeen)
        {
            high = (raw->highCounts + 2UL) / 4UL;
            measured = (high > 0xFFFFUL) ? 0xFFFFU : (uint16_t)high;
        }
        else if(raw->pinLevel != 0U)
        {
            measured = PWM_OUT_PERIOD_COUNTS;   // steady high = 100 %
        }
        else
        {
            measured = 0U;                      // steady low = 0 %
        }

        if(s_logLength < PROFILES_MAX_STEPS)
        {
            s_logAsked[s_logLength]    = askedCounts;
            s_logMeasured[s_logLength] = measured;
            s_logLength++;
        }

        if((s_logLength >= stepsInCycle) ||
           (s_logLength >= PROFILES_MAX_STEPS))
        {
            s_logState = LOG_IDLE;
            (void)Events_post(EVT_LOG_DONE, 0U);
        }
    }
}

// End of file
