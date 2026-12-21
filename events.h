//#############################################################################
// events.h - the event queue
//
// The rule of this program:
//   Interrupts never change the state of the system. They only say
//   "something happened" by putting an EVENT in this queue. The main loop
//   takes the events out, one at a time, and decides what to do.
//
// Why: every decision is then made in one place (the main loop), in the
// order things happened. An interrupt can never change the state while the
// main loop is half-way through using it.
//
// The queue is a ring buffer: a fixed array with a "write here next" index
// and a "read here next" index that both wrap round at the end.
//#############################################################################

#ifndef EVENTS_H
#define EVENTS_H

#include <stdint.h>
#include <stdbool.h>

// How many events the queue can hold. Must be a power of two (see events.c).
#define EVENTS_QUEUE_SIZE   16U

// The kinds of event.
typedef enum
{
    EVT_NONE            = 0,
    EVT_BTN_SHORT       = 1,    // button pressed and released quickly
    EVT_BTN_LONG        = 2,    // button held down for about one second
    EVT_KEY             = 3,    // a key from the serial terminal (data = key)
    EVT_PATTERN_SWAPPED = 4,    // new settings started at the end of a cycle
    EVT_LOG_DONE        = 5,    // the one-cycle measurement log is full
    EVT_FAULT           = 6     // something went wrong (data = fault code)
} EventId;

// One event: what happened, plus one small extra value.
typedef struct
{
    EventId  id;
    uint16_t data;
} Event;

// Events_init - empty the queue and clear its counters.
void Events_init(void);

// Events_post - put one event in the queue.
// Safe to call from an interrupt and from the main loop.
// Returns false if the queue was full. The event is then lost and counted.
bool Events_post(EventId id, uint16_t data);

// Events_get - take the oldest event out of the queue.
// Call from the main loop only. Returns false if the queue is empty.
bool Events_get(Event *event);

// Events_takeOverflowFlag - true if an event has been lost since the last
// call. The main loop checks this on every pass and raises a fault.
bool Events_takeOverflowFlag(void);

// Counters for the diagnostic screen.
uint16_t Events_getHighWater(void);     // most events ever waiting at once
uint16_t Events_getOverflowCount(void); // events lost because it was full
uint32_t Events_getPostedCount(void);   // events accepted so far
uint16_t Events_getDroppedCount(void); // typed keys thrown away (queue busy)
void     Events_clearCounters(void);    // zero the counters above

// Events_postIfRoom - post only if, after this event, at least "reserve"
// slots are still free. If not, the event is thrown away and counted as
// "dropped". It is NOT a lost event, so it does not cause a fault.
// Used for typed keys: a burst of typing (or a paste into the terminal)
// must never fill the queue and push out a button or pattern event.
// (Added 5 Dec 2026 after defect D-1 was found on the board.)
bool Events_postIfRoom(EventId id, uint16_t data, uint16_t reserve);

#endif // EVENTS_H
