//#############################################################################
// ui_diag.c - the diagnostic screen
//
// Every number on this screen is measured or counted by the running system.
// The screen only reads copies ("snapshots") of the numbers. Each copy is
// taken with interrupts off for a moment, so it is one consistent picture.
//#############################################################################

#include "driverlib.h"
#include "device.h"
#include "ui.h"
#include "serial.h"
#include "settings.h"
#include "pattern.h"
#include "pwm_out.h"
#include "pwm_meas.h"
#include "diag.h"
#include "tick.h"
#include "button.h"
#include "events.h"
#include "selfcheck.h"
#include "power.h"

// One nominal PWM period in stopwatch counts (5 ns): 200 MHz / 2 kHz.
#define PERIOD_COUNTS       (PWM_MEAS_COUNT_HZ / PWM_OUT_FREQ_HZ)

// How often the pattern interrupt comes, for the CPU-share sum.
//   CPU method: the step interrupt, 2000 Hz / 10 = 200 times a second.
//   DMA trial : one interrupt per pattern cycle, at most 2 a second.
#if PATTERN_USE_DMA == 0
#define PATTERN_ISR_PER_SECOND  (PWM_OUT_FREQ_HZ / PWM_OUT_PERIODS_PER_STEP)
#else
#define PATTERN_ISR_PER_SECOND  2UL
#endif

// printNs - stopwatch counts shown in nanoseconds.
static void printNs(uint32_t counts)
{
    Serial_printU32(counts * TICK_STAMP_NS);
    Serial_print(" ns");
}

// printMs - stopwatch counts shown in milliseconds with 3 decimals.
//   counts x 5 ns = counts / 200 microseconds.
static void printMs(uint32_t counts)
{
    Serial_printFixed(counts / 200UL, 3U);
    Serial_print(" ms");
}

// The DIAG screen is printed a few lines at a time (D-4 fix, 7 Dec 2026).
//
// Why: sending text waits while the 16-character send buffer is full. The
// whole screen (about 930 characters) took about 81 ms at 115200 baud, and
// the main loop could not answer the button during that time. Measured
// worst case: 81 ms + 20 ms debounce = about 101 ms, over the 100 ms limit
// (R5). Now Ui_showDiag() takes all the numbers at once (so the screen is
// still one consistent picture) and prints only the first part. Ui_service()
// prints one more part on each pass of the main loop. No part is longer than
// about 3 lines, so the loop is never blocked for more than about 20 ms.
//
// The copies are "static" (outside the stack) because they must survive from
// one main-loop pass to the next. Only the main loop uses them.
static Diag_Snapshot  d;
static Pattern_Info   p;
static Button_Stats   b;
static PwmMeas_Result m;

#define DIAG_PART_COUNT     9U

static uint16_t s_part;         // next part to print
static bool     s_printing;     // a DIAG screen is being printed

// printPart - print one part of the screen (a few lines).
static void printPart(uint16_t part)
{
    uint32_t period;
    uint32_t nsPerSecond;

    switch(part)
    {
    case 0U:
        Serial_printLine("[DIAG]");

        Serial_print(" Settings : ");
        Ui_printSettings(Fsm_getActiveSettings());
        Serial_newLine();

        Serial_print(" Uptime   : ");
        Serial_printU32(Tick_getMs());
        Serial_printLine(" ms");

        // The PWM as measured on the pin by eCAP.
        break;

    case 1U:
        Serial_print(" PWM pin  : ");
        if(m.status == PWM_MEAS_OK)
        {
            Serial_printFixed(m.freqDeciHz, 1U);
            Serial_print(" Hz, duty now ");
            Serial_printFixed((uint32_t)m.dutyTenths, 1U);
            Serial_print(" %");
        }
        else
        {
            Serial_print("no edges, pin = ");
            Serial_printU32((uint32_t)m.pinLevel);
        }
        Serial_newLine();

        // Peak duty = longest high time seen / period. If the pin was seen
        // steady high, the peak was 100 %.
        Serial_print(" Peak duty: ");
        if(d.fullOnSeen)
        {
            Serial_printLine("100.0 % (pin steady high)");
        }
        else
        {
            period = (m.status == PWM_MEAS_OK) ? m.periodCounts : PERIOD_COUNTS;
            Serial_printFixed(((d.peakHighCounts * 1000UL) + (period / 2UL)) /
                              period, 1U);
            Serial_printLine(" %");
        }
        break;

    case 2U:

        Serial_print(" Cycle    : ");
        printMs(d.cycleCounts);
        Serial_print(" = ");
        Serial_printU32((d.cycleCounts + (PERIOD_COUNTS / 2UL)) / PERIOD_COUNTS);
        Serial_printLine(" PWM periods");

        Serial_print(" Pattern  : ");
        Serial_printU32(p.stepCount);
        Serial_print(" steps, ");
        Serial_printU32(p.cycleCount);
        Serial_print(" cycles, at step ");
        Serial_printU32((uint32_t)p.index);
        Serial_print(" of ");
        Serial_printU32((uint32_t)p.steps);
        Serial_newLine();

        // The step interrupt. "Late" comes from the PWM counter (10 ns units).
        break;

    case 3U:
        Serial_print(" Step int : ");
        Serial_printU32(p.isrCount);
        Serial_print(" calls, late ");
        Serial_printU32((uint32_t)d.isrLateLastPwmCounts * 10UL);
        Serial_print(" ns (max ");
        Serial_printU32((uint32_t)d.isrLateMaxPwmCounts * 10UL);
        Serial_print("), runs ");
        printNs((uint32_t)d.isrRunLastCounts);
        Serial_print(" (max ");
        Serial_printU32((uint32_t)d.isrRunMaxCounts * TICK_STAMP_NS);
        Serial_printLine(")");

        Serial_print(" Tick int : runs max ");
        printNs((uint32_t)Tick_getLongestIsrCounts());
        Serial_newLine();
        break;

    case 4U:

        // Worst-case CPU share of the two interrupts:
        //   pattern interrupt: longest run x how often it comes per second,
        //   tick interrupt:    longest run x 1000 per second.
        //   nanoseconds used per second / 10 000 = percent x 1000.
        nsPerSecond = ((uint32_t)d.isrRunMaxCounts * TICK_STAMP_NS *
                       PATTERN_ISR_PER_SECOND) +
                      ((uint32_t)Tick_getLongestIsrCounts() * TICK_STAMP_NS *
                       TICK_HZ);
        Serial_print(" CPU use  : ");
        Serial_printFixed(nsPerSecond / 10000UL, 3U);
        Serial_printLine(" % (worst case, both interrupts)");

        Serial_print(" Main loop: longest pass ");
        printMs(d.loopMaxCounts);
        Serial_newLine();
        break;

    case 5U:

        Serial_print(" Events   : ");
        Serial_printU32(Events_getPostedCount());
        Serial_print(" posted, most waiting ");
        Serial_printU32((uint32_t)Events_getHighWater());
        Serial_print(" of ");
        Serial_printU32((uint32_t)EVENTS_QUEUE_SIZE);
        Serial_print(", lost ");
        Serial_printU32((uint32_t)Events_getOverflowCount());
        Serial_newLine();

        Serial_print(" Button   : ");
        Serial_printU32((uint32_t)b.shortCount);
        Serial_print(" short, ");
        Serial_printU32((uint32_t)b.longCount);
        Serial_print(" long, edges max ");
        Serial_printU32((uint32_t)b.maxEdgesPerPress);
        Serial_print(", slowest answer ");
        Serial_printU32(d.buttonResponseMaxMs);
        Serial_printLine(" ms");
        break;

    case 6U:

        Serial_print(" States   : ");
        Serial_printU32((uint32_t)Fsm_getTransitionCount());
        Serial_print(" changes, ");
        Serial_printU32((uint32_t)Fsm_getFaultCount());
        Serial_print(" faults, last code ");
        Serial_printU32((uint32_t)Fsm_getFaultCode());
        Serial_newLine();

        Serial_print(" Live swap: ");
        Serial_printU32((uint32_t)p.swapCount);
        Serial_print(" done, asked at step ");
        Serial_printU32((uint32_t)p.swapAskedAtStep);
        Serial_print(", waited ");
        printMs(p.swapWaitCounts);
        Serial_newLine();
        break;

    case 7U:

        Serial_print(" Safe off : ");
        if(d.safeOffCounts == DIAG_TEST_NOT_RUN)
        {
            Serial_printLine("not run");
        }
        else if(d.safeOffCounts == DIAG_TEST_TIMED_OUT)
        {
            Serial_printLine("FAILED (pin stayed high)");
        }
        else
        {
            printNs(d.safeOffCounts);
            Serial_newLine();
        }

        {
            SelfCheck_Stats sc;

            SelfCheck_getStats(&sc);
            Serial_print(" Selfcheck: ");
            Serial_printU32((uint32_t)sc.caughtCount);
            Serial_print(" caught, last after ");
            printMs(sc.lastDetectCounts);
            Serial_print(", worst normal run ");
            Serial_printU32((uint32_t)sc.longestBadRun);
            Serial_printLine(" of 20  (# = test)");
        }
        break;

    case 8U:

        {
            uint32_t windowMs;
            uint16_t awake = Power_getAwakeTenths(&windowMs);

            Serial_print(" Sleep    : ");
            Serial_print(Power_isOn() ? "on" : "off");
            Serial_print(", CPU awake ");
            Serial_printFixed((uint32_t)awake, 1U);
            Serial_print(" % over ");
            Serial_printU32(windowMs);
            Serial_printLine(" ms  (s = on/off)");
        }

        Serial_print(" Serial   : ");
        Serial_printU32((uint32_t)Serial_getErrorCount());
        Serial_print(" receive errors, ");
        Serial_printU32((uint32_t)Events_getDroppedCount());
        Serial_printLine(" typed keys dropped");

        Serial_printLine(" r = back to Run   d = refresh   l = log one cycle");
        Serial_printLine(" z = zero numbers  ! = test fault   button = Idle");
        break;

    default:
        break;
    }
}

// Ui_showDiag - take all the numbers now, print the first part now.
void Ui_showDiag(void)
{
    Diag_getSnapshot(&d);
    Pattern_getInfo(&p);
    Button_getStats(&b);
    PwmMeas_compute(&d.lastRaw, &m);

    s_part     = 0U;
    s_printing = true;
    (void)Ui_serviceDiag();
}

// Ui_serviceDiag - print the next part. Returns true if it printed one.
bool Ui_serviceDiag(void)
{
    if(!s_printing)
    {
        return false;
    }

    printPart(s_part);
    s_part++;
    if(s_part >= DIAG_PART_COUNT)
    {
        s_printing = false;
    }

    return true;
}

// Ui_stopDiag - a new screen is coming: drop the rest of the DIAG screen.
void Ui_stopDiag(void)
{
    s_printing = false;
}

// End of file
