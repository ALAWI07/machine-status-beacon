//#############################################################################
// tick.c - the 1 ms tick and the stopwatch timer (see tick.h)
//#############################################################################

#include "driverlib.h"
#include "device.h"
#include "tick.h"
#include "button.h"
#include "critical.h"

// Timer 0 counts SYSCLK cycles. 200 000 000 / 1000 = 200 000 cycles per ms.
// The timer counts from (period) down to 0, so the period is one less.
#define TICK_PERIOD_COUNTS  ((DEVICE_SYSCLK_FREQ / TICK_HZ) - 1UL)

// Shared with the interrupt, so "volatile": the compiler must read the real
// variable every time and not keep an old copy.
static volatile uint32_t s_ms;              // uptime in milliseconds
static volatile uint16_t s_longestIsr;      // longest tick interrupt, counts

__interrupt void Tick_isr(void);

void Tick_init(void)
{
    s_ms         = 0UL;
    s_longestIsr = 0U;

    // Timer 0: the 1 ms tick, with an interrupt.
    CPUTimer_stopTimer(CPUTIMER0_BASE);
    CPUTimer_setPeriod(CPUTIMER0_BASE, TICK_PERIOD_COUNTS);
    CPUTimer_setPreScaler(CPUTIMER0_BASE, 0U);
    CPUTimer_reloadTimerCounter(CPUTIMER0_BASE);
    CPUTimer_setEmulationMode(CPUTIMER0_BASE,
                              CPUTIMER_EMULATIONMODE_RUNFREE);
    CPUTimer_clearOverflowFlag(CPUTIMER0_BASE);
    CPUTimer_enableInterrupt(CPUTIMER0_BASE);

    // Timer 2: the stopwatch. Longest possible period, no interrupt.
    CPUTimer_stopTimer(CPUTIMER2_BASE);
    CPUTimer_setPeriod(CPUTIMER2_BASE, 0xFFFFFFFFUL);
    CPUTimer_setPreScaler(CPUTIMER2_BASE, 0U);
    CPUTimer_reloadTimerCounter(CPUTIMER2_BASE);
    CPUTimer_setEmulationMode(CPUTIMER2_BASE,
                              CPUTIMER_EMULATIONMODE_RUNFREE);
    CPUTimer_disableInterrupt(CPUTIMER2_BASE);

    // Tell the CPU which function to run for the Timer 0 interrupt.
    Interrupt_register(INT_TIMER0, &Tick_isr);
    Interrupt_enable(INT_TIMER0);

    CPUTimer_startTimer(CPUTIMER2_BASE);
    CPUTimer_startTimer(CPUTIMER0_BASE);
}

// Tick_isr - runs once every millisecond.
// Keep it short: it only counts and samples the button.
__interrupt void Tick_isr(void)
{
    uint32_t start;
    uint32_t run;

    start = Tick_stamp();

    s_ms++;

    Button_sample(s_ms);

    // Remember the longest run time of this interrupt (for diagnostics).
    run = Tick_elapsed(start, Tick_stamp());
    if(run > 0xFFFFUL)
    {
        run = 0xFFFFUL;
    }
    if((uint16_t)run > s_longestIsr)
    {
        s_longestIsr = (uint16_t)run;
    }

    // Timer 0 is in interrupt group 1. Acknowledge the group, or no more
    // interrupts from this group will arrive.
    Interrupt_clearACKGroup(INTERRUPT_ACK_GROUP1);
}

// Tick_getMs - a 32-bit value shared with the interrupt, so read it with
// interrupts off for a moment.
uint32_t Tick_getMs(void)
{
    uint32_t value;
    bool wasOff = Critical_enter();

    value = s_ms;

    Critical_exit(wasOff);

    return value;
}

uint32_t Tick_stamp(void)
{
    return CPUTimer_getTimerCount(CPUTIMER2_BASE);
}

// Tick_elapsed - the timer counts down, so earlier minus later.
// Unsigned subtraction gives the right answer across a wrap-round.
uint32_t Tick_elapsed(uint32_t earlierStamp, uint32_t laterStamp)
{
    return earlierStamp - laterStamp;
}

uint16_t Tick_getLongestIsrCounts(void)
{
    return s_longestIsr;
}

void Tick_clearLongestIsr(void)
{
    s_longestIsr = 0U;
}

// End of file
