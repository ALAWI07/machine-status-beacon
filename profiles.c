//#############################################################################
// profiles.c - builds the duty table for each profile (see profiles.h)
//#############################################################################

#include "profiles.h"
#include "pwm_out.h"

// Half of the ramp tables: the way up. The way down is the same, backwards.
#define HALF_STEPS      (PROFILES_RAMP_STEPS / 2U)      // 100

// The breathing curve: 101 points for the way up, from 0 (off) to 65535
// (full peak).
//
// Why a curve and not a straight ramp? The eye does not see brightness in
// a straight line. Half duty looks much brighter than "half". This table
// is shaped so that the brightness LOOKS like a smooth breath:
//
//   1. The look we want:  L(i) = 100 x (1 - cos(pi x i / 100)) / 2
//      (a smooth S-shape from 0 to 100, for i = 0 .. 100)
//   2. The CIE 1931 lightness formula gives the light needed for that look:
//        Y = L / 903.3               if L <= 8
//        Y = ((L + 16) / 116)^3      if L >  8
//   3. Stored as Y x 65535, rounded.
//
// The numbers were worked out on a PC with the small script
// tools/gen_breathing.py, so the chip needs no floating-point maths.
// "const" keeps the table out of the RAM used for variables.
static const uint16_t s_breathCurve[HALF_STEPS + 1U] =
{
        0U,     2U,     7U,    16U,    29U,    45U,    64U,    87U,
      114U,   144U,   178U,   214U,   255U,   298U,   345U,   395U,
      449U,   505U,   565U,   629U,   700U,   781U,   871U,   971U,
     1084U,  1208U,  1347U,  1500U,  1669U,  1855U,  2060U,  2285U,
     2531U,  2799U,  3091U,  3409U,  3753U,  4125U,  4526U,  4959U,
     5423U,  5921U,  6453U,  7021U,  7625U,  8268U,  8948U,  9669U,
    10429U, 11229U, 12071U, 12953U, 13876U, 14841U, 15846U, 16891U,
    17975U, 19099U, 20259U, 21456U, 22687U, 23952U, 25248U, 26573U,
    27924U, 29300U, 30697U, 32113U, 33545U, 34989U, 36442U, 37900U,
    39361U, 40820U, 42273U, 43716U, 45146U, 46558U, 47948U, 49312U,
    50646U, 51946U, 53208U, 54428U, 55602U, 56726U, 57796U, 58809U,
    59762U, 60652U, 61474U, 62227U, 62909U, 63515U, 64045U, 64497U,
    64869U, 65160U, 65368U, 65493U, 65535U
};

uint16_t Profiles_peakCounts(uint16_t dutyPercent)
{
    uint32_t counts;

    if(dutyPercent > 100U)
    {
        dutyPercent = 100U;
    }

    // 32-bit multiply on purpose: on this chip an "int" has only 16 bits,
    // and 100 x 25000 does not fit in 16 bits.
    counts = ((uint32_t)dutyPercent * (uint32_t)PWM_OUT_PERIOD_COUNTS) /
             100UL;

    return (uint16_t)counts;
}

uint16_t Profiles_ticksPerStep(Rate rate)
{
    uint16_t ticks;

    switch(rate)
    {
        case RATE_FAST:
            ticks = 1U;         // 1 x 5 ms
            break;

        case RATE_MEDIUM:
            ticks = 2U;         // 2 x 5 ms = 10 ms
            break;

        case RATE_SLOW:
        default:
            ticks = 4U;         // 4 x 5 ms = 20 ms
            break;
    }

    return ticks;
}

uint16_t Profiles_build(const Settings *settings, uint16_t *table)
{
    uint16_t steps = 0U;
    uint16_t i;
    uint16_t up;                // position on the way up: 0 .. 100
    uint32_t peak;
    uint32_t value;

    if(Settings_isValid(settings))
    {
        peak = (uint32_t)Profiles_peakCounts(settings->dutyPercent);

        switch(settings->profile)
        {
            case PROFILE_CONSTANT:
                // On at the peak for the first half, off for the second.
                steps = PROFILES_CONSTANT_STEPS;
                for(i = 0U; i < steps; i++)
                {
                    if(i < (PROFILES_CONSTANT_STEPS / 2U))
                    {
                        table[i] = (uint16_t)peak;
                    }
                    else
                    {
                        table[i] = 0U;
                    }
                }
                break;

            case PROFILE_TRIANGLE:
                // Straight line up, straight line down.
                //   i =   0 .. 100 : up   = i         (0 -> peak)
                //   i = 101 .. 199 : up   = 200 - i   (back towards 0)
                // Step 0 is off and step 100 is exactly the peak.
                steps = PROFILES_RAMP_STEPS;
                for(i = 0U; i < steps; i++)
                {
                    up = (i <= HALF_STEPS) ? i : (PROFILES_RAMP_STEPS - i);
                    value = (peak * (uint32_t)up) / (uint32_t)HALF_STEPS;
                    table[i] = (uint16_t)value;
                }
                break;

            case PROFILE_BREATHING:
                // Same idea, but the way up follows the breathing curve.
                // curve value 65535 means "full peak".
                // Largest product: 25000 x 65535, which fits in 32 bits.
                steps = PROFILES_RAMP_STEPS;
                for(i = 0U; i < steps; i++)
                {
                    up = (i <= HALF_STEPS) ? i : (PROFILES_RAMP_STEPS - i);
                    value = (peak * (uint32_t)s_breathCurve[up]) / 65535UL;
                    table[i] = (uint16_t)value;
                }
                break;

            default:
                // Cannot happen: Settings_isValid() checked the profile.
                steps = 0U;
                break;
        }
    }

    return steps;
}

// End of file
