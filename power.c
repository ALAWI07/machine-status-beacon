//#############################################################################
// power.c - let the CPU sleep when the main loop has nothing to do
// (see power.h)
//#############################################################################

#include "driverlib.h"
#include "device.h"
#include "power.h"
#include "tick.h"

// Main loop only (no interrupt touches these), so no protection needed.
static bool     s_on;           // sleep switched on?
static uint32_t s_sleepUs;      // time asleep since the last clear, in us
static uint32_t s_windowStartMs;

void Power_init(void)
{
    s_on = true;
    Power_clearStats();
}

void Power_sleep(void)
{
    uint32_t start;
    uint32_t slept;

    if(!s_on)
    {
        return;
    }

    start = Tick_stamp();

    // Stop the CPU until the next interrupt. The interrupt runs first, then
    // the CPU carries on with the line after IDLE.
    asm(" IDLE");

    // Stopwatch counts are 5 ns: 200 counts = 1 us. The time includes the
    // interrupt that woke us; that interrupt time is small (a few us) and is
    // reported on its own line on the DIAG screen.
    slept = Tick_elapsed(start, Tick_stamp()) / 200UL;

    if(s_sleepUs <= (0xFFFFFFFFUL - slept))
    {
        s_sleepUs += slept;
    }
}

void Power_toggle(void)
{
    s_on = !s_on;
    Power_clearStats();     // a new window for the new setting
}

bool Power_isOn(void)
{
    return s_on;
}

// Power_getAwakeTenths
//   asleep share (tenths of %) = asleep us / (window ms x 1000) x 1000
//                              = asleep us / window ms
uint16_t Power_getAwakeTenths(uint32_t *windowMs)
{
    uint32_t ms;
    uint32_t asleepTenths;

    ms = Tick_getMs() - s_windowStartMs;
    *windowMs = ms;

    if(ms == 0UL)
    {
        return 1000U;
    }

    asleepTenths = s_sleepUs / ms;
    if(asleepTenths > 1000UL)
    {
        asleepTenths = 1000UL;
    }

    return (uint16_t)(1000UL - asleepTenths);
}

void Power_clearStats(void)
{
    s_sleepUs       = 0UL;
    s_windowStartMs = Tick_getMs();
}

// End of file
