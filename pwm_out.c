//#############################################################################
// pwm_out.c - the beacon's PWM output (see pwm_out.h for what it offers)
//#############################################################################

#include "driverlib.h"
#include "device.h"
#include "pwm_out.h"

// The ePWM unit we use, and the blue LED pin that copies its output.
#define PWM_BASE            EPWM1_BASE
#define LED_COPY_PIN        31U         // GPIO31 = blue LED (D10)

void PwmOut_init(void)
{
    // 1. Give pin GPIO0 to the ePWM1A output.
    GPIO_setPinConfig(GPIO_0_EPWM1A);
    GPIO_setPadConfig(PWM_OUT_PIN, GPIO_PIN_TYPE_STD);
    GPIO_setQualificationMode(PWM_OUT_PIN, GPIO_QUAL_SYNC);

    // 2. Clocks. The ePWM clock is SYSCLK / 2 = 100 MHz. That is the reset
    //    default, but we set it here so the code does not depend on a default.
    //    TBCLKSYNC stops all ePWM counters while we set things up (as Lab 9).
    SysCtl_setEPWMClockDivider(SYSCTL_EPWMCLK_DIV_2);
    SysCtl_disablePeripheral(SYSCTL_PERIPH_CLK_TBCLKSYNC);

    // 3. Time base: no extra clock division, period for 2 kHz, count up-down.
    //    Phase loading is off, so no sync signal can disturb the counter.
    EPWM_setClockPrescaler(PWM_BASE, EPWM_CLOCK_DIVIDER_1,
                           EPWM_HSCLOCK_DIVIDER_1);
    EPWM_setTimeBasePeriod(PWM_BASE, PWM_OUT_PERIOD_COUNTS);
    EPWM_setPhaseShift(PWM_BASE, 0U);
    EPWM_disablePhaseShiftLoad(PWM_BASE);
    EPWM_setTimeBaseCounter(PWM_BASE, 0U);
    EPWM_setTimeBaseCounterMode(PWM_BASE, EPWM_COUNTER_MODE_UP_DOWN);

    // 4. Compare value (the duty). We write to a "shadow" copy. The hardware
    //    moves it into use only when the counter is at zero. So the duty
    //    never changes in the middle of a pulse.
    EPWM_setCounterCompareShadowLoadMode(PWM_BASE, EPWM_COUNTER_COMPARE_A,
                                         EPWM_COMP_LOAD_ON_CNTR_ZERO);
    EPWM_setCounterCompareValue(PWM_BASE, EPWM_COUNTER_COMPARE_A, 0U);

    // 5. Action qualifier: what the pin does at each compare match.
    //      counting UP   and counter = compare -> pin LOW
    //      counting DOWN and counter = compare -> pin HIGH
    //    The pin is then high for (2 x compare) counts out of (2 x period):
    //      duty = compare / period, from 0% (compare = 0) to 100%
    //      (compare = period).
    EPWM_setActionQualifierAction(PWM_BASE, EPWM_AQ_OUTPUT_A,
                                  EPWM_AQ_OUTPUT_LOW,
                                  EPWM_AQ_OUTPUT_ON_TIMEBASE_UP_CMPA);
    EPWM_setActionQualifierAction(PWM_BASE, EPWM_AQ_OUTPUT_A,
                                  EPWM_AQ_OUTPUT_HIGH,
                                  EPWM_AQ_OUTPUT_ON_TIMEBASE_DOWN_CMPA);

    // 6. Safe off. The "continuous software force" overrides the pin: while
    //    it is switched on, output A is held low whatever the counter and
    //    the duty are doing. "Immediate" makes it act at once, not at the
    //    next counter zero. We switch it on now, so the light starts off
    //    until PwmOut_release() is called.
    //
    //    Why not the trip zone, the ePWM's own safety circuit? TI reports a
    //    fault in the chip (an "erratum"): when the ePWM clock is SYSCLK / 2,
    //    as it must be at 200 MHz, a software trip (register TZFRC) or its
    //    clear (TZCLR) is sometimes missed. Those are one-off "do it now"
    //    pulses. The register used here holds a LEVEL that stays until it
    //    is changed, so there is no moment at which it can be missed.
    EPWM_setActionQualifierContSWForceShadowMode(PWM_BASE,
                                                 EPWM_AQ_SW_IMMEDIATE_LOAD);
    EPWM_setActionQualifierContSWForceAction(PWM_BASE, EPWM_AQ_OUTPUT_A,
                                             EPWM_AQ_SW_OUTPUT_LOW);

    // 7. Keep the PWM running when the debugger halts the CPU, so the light
    //    does not freeze at a breakpoint.
    EPWM_setEmulationMode(PWM_BASE, EPWM_EMULATION_FREE_RUN);

    // 8. Start the ePWM counters.
    SysCtl_enablePeripheral(SYSCTL_PERIPH_CLK_TBCLKSYNC);

    // 9. Copy the PWM pin to the blue LED, inside the chip.
    //    The ePWM cannot be connected to the LED pin directly. The X-BAR is
    //    a signal switchboard that can do it:
    //      GPIO0 pin -> Input X-BAR input 1 -> Output X-BAR output 8 -> GPIO31
    //    The LED lights when its pin is LOW, so the copy is inverted.
    XBAR_setInputPin(XBAR_INPUT1, PWM_OUT_PIN);
    XBAR_setOutputMuxConfig(XBAR_OUTPUT8, XBAR_OUT_MUX01_INPUTXBAR1);
    XBAR_enableOutputMux(XBAR_OUTPUT8, XBAR_MUX01);
    XBAR_setOutputLatchMode(XBAR_OUTPUT8, false);
    XBAR_invertOutputSignal(XBAR_OUTPUT8, true);

    GPIO_setPinConfig(GPIO_31_OUTPUTXBAR8);
    GPIO_setPadConfig(LED_COPY_PIN, GPIO_PIN_TYPE_STD);
    GPIO_setDirectionMode(LED_COPY_PIN, GPIO_DIR_MODE_OUT);
}

void PwmOut_setDutyCounts(uint16_t counts)
{
    if(counts > PWM_OUT_PERIOD_COUNTS)
    {
        counts = PWM_OUT_PERIOD_COUNTS;
    }

    EPWM_setCounterCompareValue(PWM_BASE, EPWM_COUNTER_COMPARE_A, counts);
}

void PwmOut_setDutyPercent(uint16_t percent)
{
    uint32_t counts;

    if(percent > 100U)
    {
        percent = 100U;
    }

    // The multiply is done in 32 bits on purpose. On this chip an "int" is
    // only 16 bits, and 100 x 25000 does not fit in 16 bits.
    counts = ((uint32_t)percent * (uint32_t)PWM_OUT_PERIOD_COUNTS) / 100UL;

    PwmOut_setDutyCounts((uint16_t)counts);
}

uint16_t PwmOut_getDutyCounts(void)
{
    return EPWM_getCounterCompareValue(PWM_BASE, EPWM_COUNTER_COMPARE_A);
}

// PwmOut_forceOff - hold the pin low from now on, whatever the duty is.
void PwmOut_forceOff(void)
{
    EPWM_setActionQualifierContSWForceAction(PWM_BASE, EPWM_AQ_OUTPUT_A,
                                             EPWM_AQ_SW_OUTPUT_LOW);
}

// PwmOut_release - stop holding the pin: the PWM drives it again. The pin
// stays low until the next compare event of the counter moves it.
void PwmOut_release(void)
{
    EPWM_setActionQualifierContSWForceAction(PWM_BASE, EPWM_AQ_OUTPUT_A,
                                             EPWM_AQ_SW_DISABLED);
}

// PwmOut_isForcedOff - ask the hardware register itself whether the force
// is switched on. (The two lowest bits of AQCSFRC belong to output A:
// 0 = no force, 1 = forced low.)
bool PwmOut_isForcedOff(void)
{
    return ((HWREGH(PWM_BASE + EPWM_O_AQCSFRC) & EPWM_AQCSFRC_CSFA_M) != 0U);
}

// PwmOut_readPin - read the real pin, not the value we asked for.
uint16_t PwmOut_readPin(void)
{
    return (uint16_t)GPIO_readPin(PWM_OUT_PIN);
}

void PwmOut_startStepInterrupt(void)
{
    // Ask for the interrupt when the counter reaches its top (the period
    // value). That is the middle of a PWM period. A new duty written then
    // waits in the shadow copy and is taken at the next counter zero, a
    // quarter of a millisecond later. So the write can never collide with
    // the moment the hardware takes the value.
    EPWM_setInterruptSource(PWM_BASE, EPWM_INT_TBCTR_PERIOD);

    // Only every 10th event becomes an interrupt: one interrupt per 5 ms.
    EPWM_setInterruptEventCount(PWM_BASE, PWM_OUT_PERIODS_PER_STEP);

    EPWM_clearEventTriggerInterruptFlag(PWM_BASE);
    EPWM_enableInterrupt(PWM_BASE);
}

void PwmOut_clearStepInterrupt(void)
{
    EPWM_clearEventTriggerInterruptFlag(PWM_BASE);
}

uint16_t PwmOut_countsSinceStepEvent(void)
{
    uint16_t counter;
    uint16_t late;

    // The event happened when the counter was at the top. Since then it has
    // been counting down, one count per 10 ns. So "top minus counter now"
    // is the time since the event.
    counter = EPWM_getTimeBaseCounterValue(PWM_BASE);

    if(EPWM_getTimeBaseCounterDirection(PWM_BASE) ==
       EPWM_TIME_BASE_STATUS_COUNT_DOWN)
    {
        late = PWM_OUT_PERIOD_COUNTS - counter;
    }
    else
    {
        // Already counting up again: more than half a period late.
        // (Should never happen. If it does, the big number shows it.)
        late = PWM_OUT_PERIOD_COUNTS + counter;
    }

    return late;
}

// PwmOut_startStepTrigger - used only by the DMA trial build.
void PwmOut_startStepTrigger(void)
{
    // The ePWM has a trigger output called "SOCA". It is normally used to
    // start the ADC, but the DMA controller can listen to it as well.
    // Same timing as the step interrupt: counter at the top, every 10th time.
    EPWM_setADCTriggerSource(PWM_BASE, EPWM_SOC_A, EPWM_SOC_TBCTR_PERIOD);
    EPWM_setADCTriggerEventPrescale(PWM_BASE, EPWM_SOC_A,
                                    PWM_OUT_PERIODS_PER_STEP);
    EPWM_clearADCTriggerFlag(PWM_BASE, EPWM_SOC_A);
    EPWM_enableADCTrigger(PWM_BASE, EPWM_SOC_A);
}

// PwmOut_getDutyRegister - used only by the DMA trial build.
uint16_t *PwmOut_getDutyRegister(void)
{
    // CMPA is a 32-bit register. Its upper 16-bit word holds the duty value
    // (the lower word is for the high-resolution option, not used here).
    // The upper word is at the next address, so "+ 1".
    return (uint16_t *)(PWM_BASE + EPWM_O_CMPA + 1UL);
}

// End of file
