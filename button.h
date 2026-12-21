//#############################################################################
// button.h - one push button, cleaned up in software
//
// Wiring: push button between pin GPIO16 (header J4, pin 33) and GND.
// The chip's internal pull-up holds the pin HIGH. Pressing pulls it LOW.
//
// The problem: when a real button is pressed, its metal contacts bounce.
// For a few milliseconds the pin flips between 0 and 1 many times. Without
// care, one press would look like many presses.
//
// The fix ("debouncing"): look at the pin once every millisecond. Accept a
// new level only after it has stayed the same for 20 looks in a row (20 ms).
//
// Two kinds of press are reported as events:
//   short press (pressed, then released)        -> EVT_BTN_SHORT on release
//   long press  (held for about one second)     -> EVT_BTN_LONG while held
//#############################################################################

#ifndef BUTTON_H
#define BUTTON_H

#include <stdint.h>

// The button pin.
#define BUTTON_PIN              16U

// The level must be steady for this many 1 ms samples to be accepted.
#define BUTTON_DEBOUNCE_MS      20U

// Holding the button this long makes a "long press".
#define BUTTON_LONG_PRESS_MS    1000U

// Numbers for the diagnostic screen.
typedef struct
{
    uint16_t shortCount;        // short presses reported
    uint16_t longCount;         // long presses reported
    uint16_t maxEdgesPerPress;  // most raw level changes seen in one press
                                // (more than 2 means bounce was seen)
    uint32_t lastEdgeMs;        // tick time of the first raw change of the
                                // press or release that made the last event
} Button_Stats;

// Button_init - set up the pin as an input with pull-up.
void Button_init(void);

// Button_sample - look at the pin once. Called by the 1 ms tick interrupt.
// nowMs is the tick time, used to time-stamp the press.
void Button_sample(uint32_t nowMs);

// Button_getStats - copy the numbers out (safe to call from the main loop).
void Button_getStats(Button_Stats *stats);

// Button_clearStats - zero the counters.
void Button_clearStats(void);

#endif // BUTTON_H
