//#############################################################################
// settings.c - the three user settings (see settings.h)
//#############################################################################

#include "settings.h"

void Settings_setDefaults(Settings *s)
{
    s->profile     = PROFILE_TRIANGLE;
    s->dutyPercent = 75U;
    s->rate        = RATE_FAST;
}

bool Settings_isValid(const Settings *s)
{
    bool ok = true;

    if((uint16_t)s->profile >= (uint16_t)PROFILE_COUNT)
    {
        ok = false;
    }

    if((uint16_t)s->rate >= (uint16_t)RATE_COUNT)
    {
        ok = false;
    }

    // Duty must be 25, 50, 75 or 100: inside the range, and a whole number
    // of 25 % steps.
    if((s->dutyPercent < SETTINGS_DUTY_MIN) ||
       (s->dutyPercent > SETTINGS_DUTY_MAX) ||
       ((s->dutyPercent % SETTINGS_DUTY_STEP) != 0U))
    {
        ok = false;
    }

    return ok;
}

void Settings_stepProfile(Settings *s, bool up)
{
    uint16_t value = (uint16_t)s->profile;

    if(up)
    {
        value++;
        if(value >= (uint16_t)PROFILE_COUNT)
        {
            value = 0U;
        }
    }
    else
    {
        if(value == 0U)
        {
            value = (uint16_t)PROFILE_COUNT;
        }
        value--;
    }

    s->profile = (Profile)value;
}

void Settings_stepDuty(Settings *s, bool up)
{
    if(up)
    {
        if(s->dutyPercent >= SETTINGS_DUTY_MAX)
        {
            s->dutyPercent = SETTINGS_DUTY_MIN;
        }
        else
        {
            s->dutyPercent += SETTINGS_DUTY_STEP;
        }
    }
    else
    {
        if(s->dutyPercent <= SETTINGS_DUTY_MIN)
        {
            s->dutyPercent = SETTINGS_DUTY_MAX;
        }
        else
        {
            s->dutyPercent -= SETTINGS_DUTY_STEP;
        }
    }
}

void Settings_stepRate(Settings *s, bool up)
{
    uint16_t value = (uint16_t)s->rate;

    if(up)
    {
        value++;
        if(value >= (uint16_t)RATE_COUNT)
        {
            value = 0U;
        }
    }
    else
    {
        if(value == 0U)
        {
            value = (uint16_t)RATE_COUNT;
        }
        value--;
    }

    s->rate = (Rate)value;
}

const char *Settings_profileName(Profile profile)
{
    const char *name;

    switch(profile)
    {
        case PROFILE_CONSTANT:
            name = "Constant";
            break;

        case PROFILE_TRIANGLE:
            name = "Triangle";
            break;

        case PROFILE_BREATHING:
            name = "Breathing";
            break;

        default:
            name = "?";
            break;
    }

    return name;
}

const char *Settings_rateName(Rate rate)
{
    const char *name;

    switch(rate)
    {
        case RATE_SLOW:
            name = "Slow";
            break;

        case RATE_MEDIUM:
            name = "Medium";
            break;

        case RATE_FAST:
            name = "Fast";
            break;

        default:
            name = "?";
            break;
    }

    return name;
}

// End of file
