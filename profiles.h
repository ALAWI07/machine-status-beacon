//#############################################################################
// profiles.h - turns the user's settings into a table of duty values
//
// A light pattern is just a list of duty values, played one after another.
// This module builds that list ("table") for the three profiles:
//
//   Constant  : 100 steps. Peak duty for 50 steps, then off for 50 steps.
//               The light flashes.
//   Triangle  : 200 steps. Straight ramp from off up to the peak (100
//               steps), then straight back down (100 steps).
//   Breathing : 200 steps. A smooth fade in and out, shaped so that the
//               brightness LOOKS smooth to the eye.
//
// Each table entry is a duty value in ePWM counts:
//   0 = off, PWM_OUT_PERIOD_COUNTS (25 000) = fully on.
//
// The rate sets how long each step lasts: 5, 10 or 20 ms.
//   Constant : flashes at 2, 1 or 0.5 Hz   (Fast, Medium, Slow)
//   Triangle and Breathing : one cycle takes 1, 2 or 4 s
//
// This file has no hardware in it, so it can also be tested on a PC.
//#############################################################################

#ifndef PROFILES_H
#define PROFILES_H

#include <stdint.h>
#include "settings.h"

// Table sizes, in steps.
#define PROFILES_CONSTANT_STEPS     100U
#define PROFILES_RAMP_STEPS         200U    // Triangle and Breathing
#define PROFILES_MAX_STEPS          200U    // size the table buffers need

// Profiles_build - fill "table" from the settings.
// "table" must have room for PROFILES_MAX_STEPS entries.
// Returns the number of steps in one cycle, or 0 if the settings are not
// valid (the table is then left untouched).
uint16_t Profiles_build(const Settings *settings, uint16_t *table);

// Profiles_ticksPerStep - how many 5 ms step interrupts one pattern step
// lasts: Fast = 1 (5 ms), Medium = 2 (10 ms), Slow = 4 (20 ms).
uint16_t Profiles_ticksPerStep(Rate rate);

// Profiles_peakCounts - the peak duty in ePWM counts for a duty in percent.
uint16_t Profiles_peakCounts(uint16_t dutyPercent);

#endif // PROFILES_H
