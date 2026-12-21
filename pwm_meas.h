//#############################################################################
// pwm_meas.h - measures the real PWM signal on the pin
//
// This module is the system's measuring tool. It uses the eCAP1 unit.
//
// What eCAP is, in plain words:
//   eCAP is a stopwatch inside the chip. It has a counter that counts
//   SYSCLK cycles (200 million a second, so one count = 5 nanoseconds).
//   It watches one pin. Each time the pin changes, it saves the counter
//   value and starts counting again from zero. So each saved value is the
//   time between two edges of the signal.
//
// From those times we get:
//   high time + low time = one PWM period -> frequency
//   high time / period                    -> duty cycle
//
// This is a measurement of the REAL pin, not of the value we asked for.
//
// One limit to remember: eCAP counts the same clock that makes the PWM.
// If that clock were wrong, both would be wrong together. So eCAP proves
// the duty and the pulse shape. The clock itself is checked another way
// (stopwatch test, web scope).
//
// The work is split in two so that it can be used from an interrupt:
//   PwmMeas_sample()  - fast: copy the raw times out of the hardware.
//   PwmMeas_compute() - slower maths: turn raw times into Hz and percent.
//#############################################################################

#ifndef PWM_MEAS_H
#define PWM_MEAS_H

#include <stdint.h>
#include <stdbool.h>

// The eCAP counter speed: one count per SYSCLK cycle.
#define PWM_MEAS_COUNT_HZ   200000000UL

// Longest period the maths can handle: 4 000 000 counts = 20 ms (50 Hz).
// Above this, "high x 1000" would not fit in 32 bits.
#define PWM_MEAS_MAX_PERIOD_COUNTS  4000000UL

// Raw sample: the numbers exactly as the hardware gave them.
typedef struct
{
    bool     edgesSeen;     // true if new edges arrived since the last sample
    uint32_t highCounts;    // time the pin was high, in 5 ns counts
    uint32_t lowCounts;     // time the pin was low, in 5 ns counts
    uint16_t pinLevel;      // pin level at the moment of the sample: 0 or 1
} PwmMeas_Raw;

// Result status.
//   PWM_MEAS_OK        - new edges were seen; the numbers are fresh.
//   PWM_MEAS_NO_EDGES  - the pin did not change since the last sample.
//                        Normal at 0 % and 100 % duty and when the output
//                        is forced off. Look at pinLevel instead.
//   PWM_MEAS_TOO_SLOW  - the signal is slower than 50 Hz (not our PWM).
typedef enum
{
    PWM_MEAS_OK       = 0,
    PWM_MEAS_NO_EDGES = 1,
    PWM_MEAS_TOO_SLOW = 2
} PwmMeas_Status;

// One finished measurement.
typedef struct
{
    PwmMeas_Status status;
    uint32_t highCounts;    // time the pin was high, in 5 ns counts
    uint32_t lowCounts;     // time the pin was low, in 5 ns counts
    uint32_t periodCounts;  // high + low
    uint32_t freqDeciHz;    // frequency x 10  (20000 means 2000.0 Hz)
    uint16_t dutyTenths;    // duty x 10       (500 means 50.0 %)
    uint16_t pinLevel;      // pin level: 0 = low, 1 = high
} PwmMeas_Result;

// PwmMeas_init - set up eCAP1 to time the edges on the PWM pin.
// Call it after PwmOut_init().
void PwmMeas_init(void);

// PwmMeas_sample - copy the latest raw times out of eCAP1.
// Fast (a few register reads). Safe to call from an interrupt.
// Leave at least 2 ms between calls, so a full set of edges can arrive.
// Only ONE place in the program should call this, because each call
// clears the "new edges" flags.
void PwmMeas_sample(PwmMeas_Raw *raw);

// PwmMeas_compute - turn a raw sample into frequency and duty.
// Pure maths: touches no hardware.
void PwmMeas_compute(const PwmMeas_Raw *raw, PwmMeas_Result *result);

// PwmMeas_read - sample and compute in one call (used by simple tests).
void PwmMeas_read(PwmMeas_Result *result);

#endif // PWM_MEAS_H
