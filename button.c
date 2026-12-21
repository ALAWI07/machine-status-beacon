//#############################################################################
// button.c - push button with software debounce (see button.h)
//
// Why not use the chip's own input filter ("GPIO qualification")?
//   Its longest window is 6 samples x 510 SYSCLK cycles. At 200 MHz that is
//   about 13 microseconds. Contact bounce lasts milliseconds, about a
//   thousand times longer. So the hardware filter cannot do this job.
//#############################################################################

#include "driverlib.h"
#include "device.h"
#include "button.h"
#include "events.h"
#include "critical.h"

// Pin levels. The button pulls the pin to ground.
#define LEVEL_PRESSED       0U
#define LEVEL_RELEASED      1U

// Everything below is used inside the tick interrupt.
static uint16_t s_stableLevel;      // the accepted (debounced) level
static uint16_t s_lastRawLevel;     // the raw level at the previous sample
static uint16_t s_sameCount;        // samples in a row that differ from
                                    // the accepted level
static uint16_t s_heldMs;           // how long the button has been down
static bool     s_longSent;         // long-press event already sent?
static uint16_t s_edgesThisPress;   // raw level changes in this press
static uint32_t s_firstChangeMs;    // when the level first left "stable"

// Shared with the main loop (read through Button_getStats).
static volatile Button_Stats s_stats;

void Button_init(void)
{
    GPIO_setPinConfig(GPIO_16_GPIO16);
    GPIO_setDirectionMode(BUTTON_PIN, GPIO_DIR_MODE_IN);
    GPIO_setPadConfig(BUTTON_PIN, GPIO_PIN_TYPE_PULLUP);
    GPIO_setQualificationMode(BUTTON_PIN, GPIO_QUAL_SYNC);

    s_stableLevel    = LEVEL_RELEASED;
    s_lastRawLevel   = LEVEL_RELEASED;
    s_sameCount      = 0U;
    s_heldMs         = 0U;
    s_longSent       = false;
    s_edgesThisPress = 0U;
    s_firstChangeMs  = 0UL;

    Button_clearStats();
}

// Button_sample - called once per millisecond from the tick interrupt.
void Button_sample(uint32_t nowMs)
{
    uint16_t raw;

    raw = (uint16_t)GPIO_readPin(BUTTON_PIN);

    // Count every raw change, to see how much the contacts bounce.
    if(raw != s_lastRawLevel)
    {
        if(s_edgesThisPress < 0xFFFFU)
        {
            s_edgesThisPress++;
        }
        s_lastRawLevel = raw;
    }

    // Debounce: the new level must be seen BUTTON_DEBOUNCE_MS times in a
    // row. Any sample that agrees with the accepted level starts again.
    if(raw == s_stableLevel)
    {
        s_sameCount = 0U;
    }
    else
    {
        if(s_sameCount == 0U)
        {
            // First sample of a possible change: remember when it began.
            s_firstChangeMs = nowMs;
        }

        s_sameCount++;

        if(s_sameCount >= BUTTON_DEBOUNCE_MS)
        {
            // Accepted: the button really changed.
            s_stableLevel = raw;
            s_sameCount   = 0U;

            if(raw == LEVEL_PRESSED)
            {
                // Start of a press. Decide short or long later.
                s_heldMs   = 0U;
                s_longSent = false;
            }
            else
            {
                // Released. If it was not a long press, it was a short one.
                if(!s_longSent)
                {
                    s_stats.lastEdgeMs = s_firstChangeMs;
                    if(Events_post(EVT_BTN_SHORT, 0U))
                    {
                        s_stats.shortCount++;
                    }
                }

                if(s_edgesThisPress > s_stats.maxEdgesPerPress)
                {
                    s_stats.maxEdgesPerPress = s_edgesThisPress;
                }
                s_edgesThisPress = 0U;
            }
        }
    }

    // Long press: the button has been down for one second. Report it once,
    // while the button is still held.
    if(s_stableLevel == LEVEL_PRESSED)
    {
        if(s_heldMs < 0xFFFFU)
        {
            s_heldMs++;
        }

        if((!s_longSent) && (s_heldMs >= BUTTON_LONG_PRESS_MS))
        {
            s_longSent = true;
            s_stats.lastEdgeMs = nowMs;
            if(Events_post(EVT_BTN_LONG, 0U))
            {
                s_stats.longCount++;
            }
        }
    }
}

// Button_getStats - copy all the numbers in one go, with interrupts off,
// so the copy is never half old and half new.
void Button_getStats(Button_Stats *stats)
{
    bool wasOff = Critical_enter();

    stats->shortCount       = s_stats.shortCount;
    stats->longCount        = s_stats.longCount;
    stats->maxEdgesPerPress = s_stats.maxEdgesPerPress;
    stats->lastEdgeMs       = s_stats.lastEdgeMs;

    Critical_exit(wasOff);
}

void Button_clearStats(void)
{
    bool wasOff = Critical_enter();

    s_stats.shortCount       = 0U;
    s_stats.longCount        = 0U;
    s_stats.maxEdgesPerPress = 0U;
    s_stats.lastEdgeMs       = 0UL;

    Critical_exit(wasOff);
}

// End of file
