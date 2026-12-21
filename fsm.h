//#############################################################################
// fsm.h - the state machine: the "brain" of the beacon
//
// The system is always in exactly ONE of five states:
//
//   IDLE        light off, waiting. Red LED blinks slowly ("I am alive").
//   CONFIG      the user is choosing profile, duty and rate.
//   RUN         the light is playing the chosen pattern.
//   DIAGNOSTIC  the light keeps playing; measured numbers are shown.
//   FAULT       something went wrong: light forced off until acknowledged.
//
// Rule for what counts as a state: the system must BEHAVE differently in
// it. The chosen profile, duty and rate are data, not states.
//
// Things that happen arrive as events (see events.h). For each event, the
// handler of the current state decides what to do. Only this module changes
// the state, and it is only ever called from the main loop.
//
// Transitions (the numbers are used in the test table):
//   T1 IDLE   -> CONFIG   short press or key c
//   T2 CONFIG -> RUN      short press or key g  (settings take effect)
//   T3 RUN    -> DIAG     short press or key d
//   T4 DIAG   -> IDLE     short press
//   T5 DIAG   -> RUN      key r                 (light not disturbed)
//   T6 RUN    -> CONFIG   key c                 (light keeps playing)
//   T7 any    -> FAULT    a fault event (queue overflow, or the output
//                         self-check), or the test key !
//   T8 FAULT  -> IDLE     long press or key x   (acknowledge)
//   T9 any but FAULT -> IDLE   long press or key x   (stop)
//#############################################################################

#ifndef FSM_H
#define FSM_H

#include <stdint.h>
#include <stdbool.h>
#include "events.h"
#include "settings.h"

// The five states.
typedef enum
{
    STATE_IDLE   = 0,
    STATE_CONFIG = 1,
    STATE_RUN    = 2,
    STATE_DIAG   = 3,
    STATE_FAULT  = 4,
    STATE_COUNT  = 5
} State;

// Why the system went to FAULT.
typedef enum
{
    FAULT_NONE           = 0,
    FAULT_QUEUE_OVERFLOW = 1,   // an event was lost: the queue was full
    FAULT_BAD_SETTINGS   = 2,   // settings were not valid
    FAULT_BAD_STATE      = 3,   // the state variable held an unknown value
    FAULT_TEST           = 4,   // made on purpose with the test key
    FAULT_OUTPUT_CHECK   = 5    // self-check: pin does not show the asked
                                // duty (selfcheck.h)
} FaultCode;

// Which setting the + and - keys change in CONFIG. This is a variable,
// not a state: the system behaves the same whichever one is picked.
typedef enum
{
    ITEM_PROFILE = 0,
    ITEM_DUTY    = 1,
    ITEM_RATE    = 2
} ConfigItem;

// Fsm_init - start in IDLE with the light forced off.
void Fsm_init(void);

// Fsm_handleEvent - give one event to the state machine.
void Fsm_handleEvent(const Event *event);

// Fsm_raiseFault - go to FAULT now. Used by the main loop when it sees
// that the event queue lost an event (that fault cannot arrive as an
// event, because the queue is full).
void Fsm_raiseFault(FaultCode code);

// Read-only views for the screen code.
State           Fsm_getState(void);
const Settings *Fsm_getActiveSettings(void);    // what the light plays
const Settings *Fsm_getEditSettings(void);      // what CONFIG is editing
ConfigItem      Fsm_getSelectedItem(void);
bool            Fsm_isLightOn(void);
FaultCode       Fsm_getFaultCode(void);
uint16_t        Fsm_getFaultCount(void);
uint16_t        Fsm_getTransitionCount(void);

#endif // FSM_H
