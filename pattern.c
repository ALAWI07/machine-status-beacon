//#############################################################################
// pattern.c - plays a duty table on the PWM output (see pattern.h)
//#############################################################################

#include "driverlib.h"
#include "device.h"
#include "pattern.h"
#include "profiles.h"
#include "pwm_out.h"
#include "pwm_meas.h"
#include "tick.h"
#include "events.h"
#include "diag.h"
#include "critical.h"
#include "selfcheck.h"

#if PATTERN_USE_DMA == 0     // this file is the CPU method (see pattern.h)

// The two table buffers. At any time one is "active" (being played) and the
// other is "spare" (free for building the next table).
static uint16_t s_tableA[PROFILES_MAX_STEPS];
static uint16_t s_tableB[PROFILES_MAX_STEPS];

// Player state. These are used by the step interrupt AND by the main loop.
// The main loop only touches them inside a critical section.
static volatile bool      s_playing;
static uint16_t *volatile s_active;         // table being played
static volatile uint16_t  s_steps;          // its length
static volatile uint16_t  s_ticksPerStep;   // 5 ms interrupts per step
static volatile uint16_t  s_index;          // next step to play
static volatile uint16_t  s_tickCount;      // interrupts since last step

// The table that is waiting to take over at the end of the cycle.
static volatile bool      s_swapPending;
static uint16_t *volatile s_nextTable;
static volatile uint16_t  s_nextSteps;
static volatile uint16_t  s_nextTicksPerStep;

// The step that is on the pin right now (for the measurement log).
static volatile bool      s_stepOnPin;      // false until the first step
static volatile uint16_t  s_onPinIndex;
static volatile uint16_t  s_onPinCounts;

// Counters and live-change records.
static volatile uint32_t  s_stepCount;
static volatile uint32_t  s_cycleCount;
static volatile uint32_t  s_isrCount;
static volatile uint16_t  s_swapAskedAtStep;
static volatile uint32_t  s_swapAskedStamp;
static volatile uint32_t  s_swapWaitCounts;
static volatile uint16_t  s_swapCount;

__interrupt void Pattern_isr(void);

void Pattern_init(void)
{
    uint16_t i;

    for(i = 0U; i < PROFILES_MAX_STEPS; i++)
    {
        s_tableA[i] = 0U;
        s_tableB[i] = 0U;
    }

    s_playing      = false;
    s_active       = s_tableA;
    s_steps        = PROFILES_CONSTANT_STEPS;
    s_ticksPerStep = 1U;
    s_index        = 0U;
    s_tickCount    = 0U;

    s_swapPending      = false;
    s_nextTable        = s_tableB;
    s_nextSteps        = PROFILES_CONSTANT_STEPS;
    s_nextTicksPerStep = 1U;

    s_stepOnPin   = false;
    s_onPinIndex  = 0U;
    s_onPinCounts = 0U;

    s_stepCount       = 0UL;
    s_cycleCount      = 0UL;
    s_isrCount        = 0UL;
    s_swapAskedAtStep = 0U;
    s_swapAskedStamp  = 0UL;
    s_swapWaitCounts  = 0UL;
    s_swapCount       = 0U;

    // Tell the CPU which function to run for the ePWM1 interrupt, then let
    // ePWM1 raise it every 10 PWM periods (5 ms).
    Interrupt_register(INT_EPWM1, &Pattern_isr);
    PwmOut_startStepInterrupt();
    Interrupt_enable(INT_EPWM1);
}

// Pattern_isr - the step interrupt. Runs every 5 ms.
//
// It does two jobs, in this order:
//   1. MEASURE: read the stopwatch values of the pulses that are on the pin
//      now (the result of the step that is about to end).
//   2. PLAY: if it is time for the next step, write the next duty value.
__interrupt void Pattern_isr(void)
{
    uint32_t    start;
    uint16_t    late;
    uint16_t    next;
    PwmMeas_Raw raw;

    // How late did we start, and when (for the timing statistics)?
    late  = PwmOut_countsSinceStepEvent();
    start = Tick_stamp();

    s_isrCount++;

    // 1. MEASURE the real pulses on the pin.
    PwmMeas_sample(&raw);
    Diag_noteSample(&raw);

    // 1b. SELF-CHECK: does the pin show the duty we asked for? (selfcheck.h)
    //     s_onPinCounts is the value that was on the pin during this sample;
    //     the next value is only written below.
    if(s_playing && s_stepOnPin)
    {
        SelfCheck_onSample(s_onPinCounts, &raw, start);
    }

    // 2. PLAY.
    if(s_playing)
    {
        s_tickCount++;

        if(s_tickCount >= s_ticksPerStep)
        {
            s_tickCount = 0U;

            // The step on the pin has finished. Hand its measurement to the
            // log (the log only keeps it while a recording is running).
            if(s_stepOnPin)
            {
                Diag_noteStepEnd(s_onPinIndex, s_steps, s_onPinCounts, &raw);
            }

            // Step 0 is the start of a new cycle. This is the ONLY place
            // where a waiting table can take over.
            if(s_index == 0U)
            {
                s_cycleCount++;
                Diag_noteCycleStart(start);

                if(s_swapPending)
                {
                    s_active       = s_nextTable;
                    s_steps        = s_nextSteps;
                    s_ticksPerStep = s_nextTicksPerStep;
                    s_swapPending  = false;

                    s_swapWaitCounts = Tick_elapsed(s_swapAskedStamp, start);
                    s_swapCount++;

                    (void)Events_post(EVT_PATTERN_SWAPPED, 0U);
                }
            }

            // Write the next duty value. The PWM hardware takes it at the
            // start of the next PWM period (0.25 ms from now).
            next = s_active[s_index];
            PwmOut_setDutyCounts(next);

            s_stepOnPin   = true;
            s_onPinIndex  = s_index;
            s_onPinCounts = next;
            s_stepCount++;

            // Move on, and wrap round at the end of the table.
            s_index++;
            if(s_index >= s_steps)
            {
                s_index = 0U;
            }
        }
    }

    // Tell ePWM1 and the interrupt controller (group 3) "handled".
    PwmOut_clearStepInterrupt();
    Interrupt_clearACKGroup(INTERRUPT_ACK_GROUP3);

    Diag_noteStepIsr(late, Tick_elapsed(start, Tick_stamp()));
}

bool Pattern_load(const Settings *settings)
{
    uint16_t *spare;
    uint16_t  steps;
    bool      wasOff;
    bool      ok = false;

    // If an earlier change is still waiting, cancel it first. After this
    // the interrupt will not touch the spare table while we rebuild it.
    wasOff = Critical_enter();
    s_swapPending = false;
    spare = (s_active == s_tableA) ? s_tableB : s_tableA;
    Critical_exit(wasOff);

    // Build the new table in the spare buffer. This takes a while (about
    // 200 multiply-and-divide sums), so it is done with interrupts ON. The
    // light keeps playing the old table meanwhile.
    steps = Profiles_build(settings, spare);

    if(steps != 0U)
    {
        wasOff = Critical_enter();

        if(s_playing)
        {
            // Hand over at the end of the cycle (done by the interrupt).
            s_nextTable        = spare;
            s_nextSteps        = steps;
            s_nextTicksPerStep = Profiles_ticksPerStep(settings->rate);
            s_swapAskedAtStep  = s_index;
            s_swapAskedStamp   = Tick_stamp();
            s_swapPending      = true;
        }
        else
        {
            // Nothing is playing: use the new table straight away.
            s_active       = spare;
            s_steps        = steps;
            s_ticksPerStep = Profiles_ticksPerStep(settings->rate);
            s_index        = 0U;
        }

        Critical_exit(wasOff);
        ok = true;
    }

    return ok;
}

void Pattern_start(void)
{
    bool wasOff = Critical_enter();

    s_index     = 0U;
    s_stepOnPin = false;

    // Make the very next step interrupt play step 0.
    s_tickCount = s_ticksPerStep;

    // A fresh start: the next cycle must not be timed from a cycle start
    // that happened before the stop (defect D-2). Done before s_playing is
    // set, with interrupts still off, so the step interrupt cannot slip in
    // between. (Critical sections may nest: see critical.h.)
    Diag_forgetCycleStart();
    SelfCheck_reset();          // re-arm the output self-check
    s_playing   = true;

    Critical_exit(wasOff);
}

void Pattern_stop(void)
{
    bool wasOff = Critical_enter();

    s_playing     = false;
    s_swapPending = false;
    s_stepOnPin   = false;

    Critical_exit(wasOff);
}

// Pattern_getInfo - one consistent copy, taken with interrupts off.
void Pattern_getInfo(Pattern_Info *info)
{
    bool wasOff = Critical_enter();

    info->playing         = s_playing;
    info->swapPending     = s_swapPending;
    info->steps           = s_steps;
    info->ticksPerStep    = s_ticksPerStep;
    info->index           = s_index;
    info->stepCount       = s_stepCount;
    info->cycleCount      = s_cycleCount;
    info->isrCount        = s_isrCount;
    info->swapAskedAtStep = s_swapAskedAtStep;
    info->swapWaitCounts  = s_swapWaitCounts;
    info->swapCount       = s_swapCount;

    Critical_exit(wasOff);
}

#endif // PATTERN_USE_DMA == 0

// End of file
