//#############################################################################
// critical.h - short "do not disturb" sections
//
// Why this exists:
//   Some data is used by both the interrupts and the main loop. If an
//   interrupt arrives while the main loop is half-way through reading or
//   changing that data, the main loop can see a mixed-up value.
//   On this CPU a 16-bit read is one step and is always safe. A 32-bit value
//   or a group of values can be split, so it needs protection.
//
// How to use it:
//       bool wasOff = Critical_enter();   // interrupts off
//       ... a few short lines ...
//       Critical_exit(wasOff);            // back to how it was
//
//   "Back to how it was" matters. Inside an interrupt, interrupts are already
//   off, and they must stay off when we leave. So the same code is safe in
//   the main loop and inside an interrupt.
//
// Keep these sections very short. While interrupts are off, the pattern
// interrupt has to wait.
//#############################################################################

#ifndef CRITICAL_H
#define CRITICAL_H

#include "driverlib.h"

// Critical_enter - switch interrupts off.
// Returns true if they were already off before the call.
static inline bool Critical_enter(void)
{
    return Interrupt_disableGlobal();
}

// Critical_exit - switch interrupts back on, but only if they were on before.
static inline void Critical_exit(bool wasOff)
{
    if(!wasOff)
    {
        (void)Interrupt_enableGlobal();
    }
}

#endif // CRITICAL_H
