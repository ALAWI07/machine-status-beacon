//#############################################################################
// pwm_out.h - the beacon's PWM output
//
// What this module does:
//   - Makes a 2 kHz PWM signal on pin GPIO0 (header J4, pin 40) with ePWM1.
//   - Copies that signal to the blue board LED inside the chip (no wire).
//   - Can force the output off at once, whatever the duty is ("safe off").
//   - Can raise an interrupt every 10 PWM periods. That is the "pattern
//     step" clock of the whole system (5 ms).
//
// Only this file and pwm_out.c touch the ePWM1 hardware.
//#############################################################################

#ifndef PWM_OUT_H
#define PWM_OUT_H

#include <stdint.h>
#include <stdbool.h>

// Clock that drives the ePWM counter. On this chip it is SYSCLK / 2.
// SYSCLK is 200 MHz, so the ePWM counts at 100 MHz (one count = 10 ns).
#define PWM_OUT_CLOCK_HZ        100000000UL

// PWM frequency. 2 kHz is far too fast for the eye to see as flicker.
#define PWM_OUT_FREQ_HZ         2000UL

// The counter counts up to this value and back down to 0 ("up-down" mode).
// One full PWM period = 2 x this many counts.
//   100 000 000 / (2 x 2000) = 25 000 counts
#define PWM_OUT_PERIOD_COUNTS   ((uint16_t)(PWM_OUT_CLOCK_HZ / \
                                            (2UL * PWM_OUT_FREQ_HZ)))

// The step interrupt comes once every this many PWM periods.
//   10 periods x 0.5 ms = 5 ms.   (The hardware allows 1 to 15.)
#define PWM_OUT_PERIODS_PER_STEP    10U

// The pin that carries the PWM signal.
#define PWM_OUT_PIN             0U

// PwmOut_init - set up ePWM1, the pin, and the copy to the blue LED.
// After this call the PWM is running at 0 % duty and is FORCED OFF.
// Call PwmOut_release() to let it drive the pin.
void PwmOut_init(void);

// PwmOut_setDutyCounts - set the duty in counter units.
//   0 = always off, PWM_OUT_PERIOD_COUNTS = always on.
// The new value takes effect at the start of the next PWM period, so a
// pulse is never cut short.
void PwmOut_setDutyCounts(uint16_t counts);

// PwmOut_setDutyPercent - set the duty in percent, 0 to 100.
void PwmOut_setDutyPercent(uint16_t percent);

// PwmOut_getDutyCounts - read back the duty value that was last written.
uint16_t PwmOut_getDutyCounts(void);

// PwmOut_forceOff - drive the pin low now, whatever the duty is.
// Uses the ePWM "continuous software force", which overrides the pin. It
// does not depend on the duty value or on the pattern code still running.
void PwmOut_forceOff(void);

// PwmOut_release - undo PwmOut_forceOff: the PWM drives the pin again.
void PwmOut_release(void);

// PwmOut_isForcedOff - true while the output is forced off.
bool PwmOut_isForcedOff(void);

// PwmOut_readPin - the real level of the PWM pin right now: 0 or 1.
uint16_t PwmOut_readPin(void);

// PwmOut_startStepInterrupt - make ePWM1 ask for an interrupt once every
// PWM_OUT_PERIODS_PER_STEP periods, at the middle of the period (the moment
// the counter is at its top). The caller must register the interrupt
// function for INT_EPWM1.
void PwmOut_startStepInterrupt(void);

// PwmOut_clearStepInterrupt - tell ePWM1 "interrupt handled". Without this
// the next step interrupt would never come.
void PwmOut_clearStepInterrupt(void);

// PwmOut_countsSinceStepEvent - how long ago the step event happened, in
// ePWM counts (10 ns each). Call it at the very start of the interrupt
// function: the answer is how late the interrupt started.
uint16_t PwmOut_countsSinceStepEvent(void);

// The next two functions are used only by the DMA trial build.
//
// PwmOut_startStepTrigger - make ePWM1 send a trigger pulse to the DMA
// controller once every PWM_OUT_PERIODS_PER_STEP periods, at the same moment
// the step interrupt would come. No CPU interrupt is involved.
//
// PwmOut_getDutyRegister - the address of the duty register, so that the
// DMA controller can write to it.
void      PwmOut_startStepTrigger(void);
uint16_t *PwmOut_getDutyRegister(void);

#endif // PWM_OUT_H
