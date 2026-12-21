//#############################################################################
// pwm_meas.c - measures the real PWM signal (see pwm_meas.h)
//
// Based on the TI C2000Ware example "ecap_ex2_capture_pwm", with three
// changes: we read the flags instead of using an eCAP interrupt, we run
// for ever instead of stopping after four edges, and we keep the sync
// input switched off (see step 6 below).
//#############################################################################

#include "driverlib.h"
#include "device.h"
#include "pwm_out.h"
#include "pwm_meas.h"

#define CAP_BASE            ECAP1_BASE

// All four "edge seen" flags of the eCAP, plus the counter-overflow flag.
#define CAP_ALL_FLAGS       (ECAP_ISR_SOURCE_CAPTURE_EVENT_1 | \
                             ECAP_ISR_SOURCE_CAPTURE_EVENT_2 | \
                             ECAP_ISR_SOURCE_CAPTURE_EVENT_3 | \
                             ECAP_ISR_SOURCE_CAPTURE_EVENT_4 | \
                             ECAP_ISR_SOURCE_COUNTER_OVERFLOW)

void PwmMeas_init(void)
{
    // 1. Connect the PWM pin to the eCAP1 input, inside the chip.
    //    Input X-BAR input 7 is the one wired to eCAP1.
    XBAR_setInputPin(XBAR_INPUT7, PWM_OUT_PIN);

    // 2. Stop everything while we set up. We do not use eCAP interrupts.
    ECAP_disableInterrupt(CAP_BASE, CAP_ALL_FLAGS);
    ECAP_clearInterrupt(CAP_BASE, CAP_ALL_FLAGS);
    ECAP_disableTimeStampCapture(CAP_BASE);
    ECAP_stopCounter(CAP_BASE);

    // 3. Capture mode (not PWM mode), running for ever: after the 4th edge
    //    it starts again at the 1st. Every edge is used (no prescaler).
    ECAP_enableCaptureMode(CAP_BASE);
    ECAP_setCaptureMode(CAP_BASE, ECAP_CONTINUOUS_CAPTURE_MODE, ECAP_EVENT_4);
    ECAP_setEventPrescaler(CAP_BASE, 0U);

    // 4. Which edge each of the four captures waits for:
    //      capture 1: rising    capture 2: falling
    //      capture 3: rising    capture 4: falling
    ECAP_setEventPolarity(CAP_BASE, ECAP_EVENT_1, ECAP_EVNT_RISING_EDGE);
    ECAP_setEventPolarity(CAP_BASE, ECAP_EVENT_2, ECAP_EVNT_FALLING_EDGE);
    ECAP_setEventPolarity(CAP_BASE, ECAP_EVENT_3, ECAP_EVNT_RISING_EDGE);
    ECAP_setEventPolarity(CAP_BASE, ECAP_EVENT_4, ECAP_EVNT_FALLING_EDGE);

    // 5. Reset the counter at every edge. Each saved value is then the time
    //    since the edge before it:
    //      capture 2 = rising -> falling = HIGH time
    //      capture 3 = falling -> rising = LOW time
    ECAP_enableCounterResetOnEvent(CAP_BASE, ECAP_EVENT_1);
    ECAP_enableCounterResetOnEvent(CAP_BASE, ECAP_EVENT_2);
    ECAP_enableCounterResetOnEvent(CAP_BASE, ECAP_EVENT_3);
    ECAP_enableCounterResetOnEvent(CAP_BASE, ECAP_EVENT_4);

    // 6. Keep sync signals away from the counter.
    //    On this chip the "external sync" line listens to pin GPIO0 after
    //    reset, and GPIO0 is our PWM pin. If the eCAP counter accepted
    //    sync pulses, every PWM edge would reset it and the readings would
    //    be wrong. (A TI forum thread shows exactly this problem.)
    ECAP_disableLoadCounter(CAP_BASE);
    ECAP_setSyncOutMode(CAP_BASE, ECAP_SYNC_OUT_DISABLED);

    // 7. Keep counting when the debugger halts the CPU.
    ECAP_setEmulationMode(CAP_BASE, ECAP_EMULATION_FREE_RUN);

    // 8. Go.
    ECAP_startCounter(CAP_BASE);
    ECAP_enableTimeStampCapture(CAP_BASE);
    ECAP_reArm(CAP_BASE);
}

void PwmMeas_sample(PwmMeas_Raw *raw)
{
    uint16_t flags;
    uint16_t tries;
    uint32_t high;
    uint32_t low;
    uint32_t highAgain;

    raw->pinLevel = PwmOut_readPin();

    // Has a full set of four edges arrived since the last sample?
    // If not, the saved times are old. This happens at 0 % and 100 % duty,
    // where the pin never changes.
    flags = ECAP_getInterruptSource(CAP_BASE);

    if((flags & ECAP_ISR_SOURCE_CAPTURE_EVENT_4) == 0U)
    {
        raw->edgesSeen  = false;
        raw->highCounts = 0UL;
        raw->lowCounts  = 0UL;
    }
    else
    {
        // Read the high time and the low time. The eCAP keeps capturing
        // while we read, so read the high time twice. If it changed in
        // between, a new edge arrived during the read: try again.
        tries = 3U;
        do
        {
            high      = ECAP_getEventTimeStamp(CAP_BASE, ECAP_EVENT_2);
            low       = ECAP_getEventTimeStamp(CAP_BASE, ECAP_EVENT_3);
            highAgain = ECAP_getEventTimeStamp(CAP_BASE, ECAP_EVENT_2);
            tries--;
        } while((high != highAgain) && (tries > 0U));

        raw->edgesSeen  = true;
        raw->highCounts = high;
        raw->lowCounts  = low;
    }

    // Clear the flags, so the next sample can tell whether new edges came.
    ECAP_clearInterrupt(CAP_BASE, CAP_ALL_FLAGS);
}

void PwmMeas_compute(const PwmMeas_Raw *raw, PwmMeas_Result *result)
{
    uint32_t period;

    // Start from "nothing measured".
    result->status       = PWM_MEAS_NO_EDGES;
    result->highCounts   = 0UL;
    result->lowCounts    = 0UL;
    result->periodCounts = 0UL;
    result->freqDeciHz   = 0UL;
    result->dutyTenths   = 0U;
    result->pinLevel     = raw->pinLevel;

    if(raw->edgesSeen)
    {
        period = raw->highCounts + raw->lowCounts;

        if((period == 0UL) || (period > PWM_MEAS_MAX_PERIOD_COUNTS))
        {
            result->status = PWM_MEAS_TOO_SLOW;
        }
        else
        {
            // All sums fit in 32 bits (largest: 4 000 000 x 1000).
            //   frequency x 10 = (counts per second x 10) / period
            //   duty x 10      = (high x 1000) / period, rounded to nearest
            result->status       = PWM_MEAS_OK;
            result->highCounts   = raw->highCounts;
            result->lowCounts    = raw->lowCounts;
            result->periodCounts = period;
            result->freqDeciHz   = (PWM_MEAS_COUNT_HZ * 10UL) / period;
            result->dutyTenths   = (uint16_t)(((raw->highCounts * 1000UL) +
                                               (period / 2UL)) / period);
        }
    }
}

void PwmMeas_read(PwmMeas_Result *result)
{
    PwmMeas_Raw raw;

    PwmMeas_sample(&raw);
    PwmMeas_compute(&raw, result);
}

// End of file
