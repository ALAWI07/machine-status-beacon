//#############################################################################
// pattern_dma.c - TRIAL: play the duty table with the DMA controller
//
// This file is only compiled in when PATTERN_USE_DMA is 1 (see pattern.h).
// It offers the same functions as pattern.c, so nothing else in the program
// has to change. It exists to answer one design question by measurement:
//
//     "Is it worth letting the DMA controller write the duty values,
//      instead of the CPU?"
//
// How it works:
//   The table lives in a RAM block the DMA controller can reach ("GS RAM").
//   Every 5 ms the ePWM sends a trigger pulse to the DMA. On each trigger
//   the DMA copies ONE word from the table to the PWM duty register and
//   moves on to the next word. After the last word it starts again by
//   itself. The CPU does nothing per step. It gets one interrupt per cycle.
//
//   For the Medium and Slow rates each table value is stored 2 or 4 times,
//   because the trigger cannot be made slower than once per 15 PWM periods.
//
// What this trial build can NOT do (the CPU method can):
//   - change settings at the end of a cycle: a new table restarts at once;
//   - record the per-step measurement log (there is no step interrupt);
//   - track the peak duty (the pin is sampled only once per cycle).
//
// Set up as in the TI C2000Ware example "epwm_ex9_dma" and Lab 10.
//#############################################################################

#include "driverlib.h"
#include "device.h"
#include "pattern.h"
#include "profiles.h"
#include "pwm_out.h"
#include "pwm_meas.h"
#include "tick.h"
#include "diag.h"
#include "critical.h"

#if PATTERN_USE_DMA == 1

#define PLAY_DMA            DMA_CH1_BASE     // the DMA channel we use

// Room for the longest table: 200 steps, each stored up to 4 times.
#define DMA_MAX_WORDS       (PROFILES_MAX_STEPS * 4U)

// The table the DMA reads. The pragma puts it in the GS RAM block named
// "ramgs0" in the linker file. The DMA controller cannot read the RAM where
// ordinary variables live.
#pragma DATA_SECTION(s_dmaTable, "ramgs0");
static uint16_t s_dmaTable[DMA_MAX_WORDS];

// Work buffer: the table with one entry per step, before it is spread out.
static uint16_t s_stepTable[PROFILES_MAX_STEPS];

static volatile bool     s_playing;
static volatile uint16_t s_steps;
static volatile uint16_t s_ticksPerStep;
static volatile uint32_t s_cycleCount;
static volatile uint32_t s_isrCount;

__interrupt void Pattern_dmaIsr(void);

void Pattern_init(void)
{
    s_playing      = false;
    s_steps        = PROFILES_CONSTANT_STEPS;
    s_ticksPerStep = 1U;
    s_cycleCount   = 0UL;
    s_isrCount     = 0UL;

    // Reset the DMA controller and let it keep running when the debugger
    // halts the CPU (like the PWM itself).
    DMA_initController();
    DMA_setEmulationMode(DMA_EMULATION_FREE_RUN);

    // Give the DMA controller access to the ePWM registers. They are in
    // "peripheral frame 1". (Lab 10 only copied RAM to RAM and did not need
    // frame 1. Here we do.)
    SysCtl_selectSecController(SYSCTL_SEC_CONTROLLER_DMA,
                               SYSCTL_SEC_CONTROLLER_DMA);

    // One interrupt at the end of each pass through the table.
    Interrupt_register(INT_DMA_CH1, &Pattern_dmaIsr);
    Interrupt_enable(INT_DMA_CH1);

    // The 5 ms trigger from the PWM to the DMA.
    PwmOut_startStepTrigger();
}

// Pattern_dmaIsr - runs once per pattern cycle (not once per step).
__interrupt void Pattern_dmaIsr(void)
{
    uint32_t    start;
    PwmMeas_Raw raw;

    start = Tick_stamp();

    s_isrCount++;
    s_cycleCount++;

    PwmMeas_sample(&raw);
    Diag_noteSample(&raw);
    Diag_noteCycleStart(start);

    // DMA interrupts are in group 7.
    Interrupt_clearACKGroup(INTERRUPT_ACK_GROUP7);

    Diag_noteStepIsr(0U, Tick_elapsed(start, Tick_stamp()));
}

bool Pattern_load(const Settings *settings)
{
    uint16_t steps;
    uint16_t ticks;
    uint16_t i;
    uint16_t k;
    uint16_t words;
    bool     ok = false;

    steps = Profiles_build(settings, s_stepTable);

    if(steps != 0U)
    {
        ticks = Profiles_ticksPerStep(settings->rate);

        // Stop the DMA while its table is rebuilt. (This is the limit of
        // the trial: the new pattern starts at once, not at a cycle end.)
        // The soft reset makes the DMA forget where it was in the old table.
        DMA_stopChannel(PLAY_DMA);
        DMA_triggerSoftReset(PLAY_DMA);

        // Spread the table out: each step value "ticks" times in a row.
        words = 0U;
        for(i = 0U; i < steps; i++)
        {
            for(k = 0U; k < ticks; k++)
            {
                s_dmaTable[words] = s_stepTable[i];
                words++;
            }
        }

        // From the table to the duty register:
        //   one 16-bit word per trigger; after each word the source moves
        //   on by one and the destination stays where it is;
        //   "words" triggers make one full pass; then start again.
        DMA_configAddresses(PLAY_DMA, PwmOut_getDutyRegister(), s_dmaTable);
        DMA_configBurst(PLAY_DMA, 1U, 0, 0);
        DMA_configTransfer(PLAY_DMA, (uint32_t)words, 1, 0);
        DMA_configMode(PLAY_DMA, DMA_TRIGGER_EPWM1SOCA,
                       (DMA_CFG_ONESHOT_DISABLE | DMA_CFG_CONTINUOUS_ENABLE |
                        DMA_CFG_SIZE_16BIT));
        DMA_setInterruptMode(PLAY_DMA, DMA_INT_AT_END);
        DMA_enableInterrupt(PLAY_DMA);
        DMA_clearTriggerFlag(PLAY_DMA);
        DMA_enableTrigger(PLAY_DMA);

        s_steps        = steps;
        s_ticksPerStep = ticks;

        if(s_playing)
        {
            DMA_startChannel(PLAY_DMA);
        }

        ok = true;
    }

    return ok;
}

void Pattern_start(void)
{
    // Same fix as in pattern.c (defect D-2): do not time the first cycle
    // from a cycle start that happened before the stop.
    Diag_forgetCycleStart();
    s_playing = true;
    DMA_startChannel(PLAY_DMA);
}

void Pattern_stop(void)
{
    DMA_stopChannel(PLAY_DMA);
    DMA_triggerSoftReset(PLAY_DMA);     // next start begins at step 0
    s_playing = false;
}

void Pattern_getInfo(Pattern_Info *info)
{
    bool wasOff = Critical_enter();

    info->playing         = s_playing;
    info->swapPending     = false;
    info->steps           = s_steps;
    info->ticksPerStep    = s_ticksPerStep;
    info->index           = 0U;         // not known: the DMA keeps its own
    info->stepCount       = s_cycleCount * (uint32_t)s_steps;
    info->cycleCount      = s_cycleCount;
    info->isrCount        = s_isrCount;
    info->swapAskedAtStep = 0U;
    info->swapWaitCounts  = 0UL;
    info->swapCount       = 0U;

    Critical_exit(wasOff);
}

#endif // PATTERN_USE_DMA == 1

// End of file
