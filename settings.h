//#############################################################################
// settings.h - the three things the user can choose
//
//   A. Profile : Constant (flashing), Triangle (ramp), Breathing (smooth fade)
//   B. Duty    : 25, 50, 75 or 100 %  (the peak brightness)
//   C. Rate    : Slow, Medium or Fast
//
// The settings are plain DATA. They are not states of the state machine.
// This file has no hardware in it, so it can also be tested on a PC.
//#############################################################################

#ifndef SETTINGS_H
#define SETTINGS_H

#include <stdint.h>
#include <stdbool.h>

// A. Output profile.
typedef enum
{
    PROFILE_CONSTANT  = 0,      // flashes on and off  (meaning: warning)
    PROFILE_TRIANGLE  = 1,      // ramps up, ramps down (meaning: busy)
    PROFILE_BREATHING = 2,      // smooth fade in and out (meaning: standby)
    PROFILE_COUNT     = 3       // how many profiles there are
} Profile;

// B. Peak duty, in percent.
#define SETTINGS_DUTY_MIN    25U
#define SETTINGS_DUTY_MAX    100U
#define SETTINGS_DUTY_STEP   25U

// C. Update rate.
typedef enum
{
    RATE_SLOW   = 0,            // one pattern step every 20 ms
    RATE_MEDIUM = 1,            // one pattern step every 10 ms
    RATE_FAST   = 2,            // one pattern step every 5 ms
    RATE_COUNT  = 3             // how many rates there are
} Rate;

// One complete set of settings.
typedef struct
{
    Profile  profile;
    uint16_t dutyPercent;
    Rate     rate;
} Settings;

// Settings_setDefaults - fill in the power-up settings (Triangle, 75 %, Fast).
void Settings_setDefaults(Settings *s);

// Settings_isValid - true if every field holds an allowed value.
// The pattern code checks this before it uses the settings.
bool Settings_isValid(const Settings *s);

// Step one setting to its next (up = true) or previous (up = false) value.
// At the end of the list the value wraps round to the other end.
void Settings_stepProfile(Settings *s, bool up);
void Settings_stepDuty(Settings *s, bool up);
void Settings_stepRate(Settings *s, bool up);

// Names for the screen.
const char *Settings_profileName(Profile profile);
const char *Settings_rateName(Rate rate);

#endif // SETTINGS_H
