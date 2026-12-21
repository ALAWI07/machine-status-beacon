//#############################################################################
// events.c - the event queue (see events.h)
//#############################################################################

#include "events.h"
#include "critical.h"

// Because the size is a power of two, "index AND mask" wraps an index back
// to 0 at the end of the array. It is a fast way to do "index modulo size".
#define EVENTS_INDEX_MASK   (EVENTS_QUEUE_SIZE - 1U)

// The queue itself. Only this file can touch these.
static Event    s_queue[EVENTS_QUEUE_SIZE];
static uint16_t s_writeIndex;       // where the next posted event goes
static uint16_t s_readIndex;        // where the oldest waiting event is
static uint16_t s_count;            // how many events are waiting now

// These two are read by the main loop without switching interrupts off
// (a 16-bit read is one step), so they are "volatile".
static volatile uint16_t s_highWater;       // largest s_count ever seen
static volatile uint16_t s_overflowCount;   // events lost: queue was full
static volatile bool     s_overflowFlag;    // set when an event is lost,
                                            // cleared when the main loop
                                            // has seen it
static uint32_t s_postedCount;      // events accepted
static uint16_t s_droppedCount;     // typed keys thrown away (D-1 fix)

void Events_init(void)
{
    bool wasOff = Critical_enter();

    s_writeIndex    = 0U;
    s_readIndex     = 0U;
    s_count         = 0U;
    s_highWater     = 0U;
    s_overflowCount = 0U;
    s_overflowFlag  = false;
    s_postedCount   = 0UL;
    s_droppedCount  = 0U;

    Critical_exit(wasOff);
}

// Events_postIfRoom - see events.h. The free-space check and the post must
// happen together, so interrupts stay off for both.
bool Events_postIfRoom(EventId id, uint16_t data, uint16_t reserve)
{
    bool accepted;
    bool wasOff = Critical_enter();

    if((s_count + 1U + reserve) > EVENTS_QUEUE_SIZE)
    {
        if(s_droppedCount < 0xFFFFU)
        {
            s_droppedCount++;
        }
        accepted = false;
    }
    else
    {
        accepted = Events_post(id, data);   // safe: interrupts already off
    }

    Critical_exit(wasOff);

    return accepted;
}

uint16_t Events_getDroppedCount(void)
{
    return s_droppedCount;
}

bool Events_post(EventId id, uint16_t data)
{
    bool accepted;
    bool wasOff;

    // Interrupts off: the tick interrupt, the pattern interrupt and the main
    // loop can all post. Without this, two of them could use the same slot.
    wasOff = Critical_enter();

    if(s_count >= EVENTS_QUEUE_SIZE)
    {
        // Full. Do not overwrite old events: count the loss instead.
        // The main loop sees the flag and raises a fault.
        if(s_overflowCount < 0xFFFFU)
        {
            s_overflowCount++;
        }
        s_overflowFlag = true;
        accepted = false;
    }
    else
    {
        s_queue[s_writeIndex].id   = id;
        s_queue[s_writeIndex].data = data;
        s_writeIndex = (s_writeIndex + 1U) & EVENTS_INDEX_MASK;
        s_count++;
        s_postedCount++;

        if(s_count > s_highWater)
        {
            s_highWater = s_count;
        }
        accepted = true;
    }

    Critical_exit(wasOff);

    return accepted;
}

bool Events_get(Event *event)
{
    bool found;
    bool wasOff;

    wasOff = Critical_enter();

    if(s_count == 0U)
    {
        found = false;
    }
    else
    {
        *event = s_queue[s_readIndex];
        s_readIndex = (s_readIndex + 1U) & EVENTS_INDEX_MASK;
        s_count--;
        found = true;
    }

    Critical_exit(wasOff);

    return found;
}

// Events_getHighWater - a 16-bit read is one step, so no protection needed.
uint16_t Events_getHighWater(void)
{
    return s_highWater;
}

uint16_t Events_getOverflowCount(void)
{
    return s_overflowCount;
}

// Events_takeOverflowFlag - "has an event been lost since I last asked?"
// Reading and clearing happen together with interrupts off, so a loss that
// happens at the same moment cannot be missed.
bool Events_takeOverflowFlag(void)
{
    bool lost;
    bool wasOff = Critical_enter();

    lost = s_overflowFlag;
    s_overflowFlag = false;

    Critical_exit(wasOff);

    return lost;
}

// Events_getPostedCount - 32-bit value, so read it with interrupts off.
uint32_t Events_getPostedCount(void)
{
    uint32_t value;
    bool wasOff = Critical_enter();

    value = s_postedCount;

    Critical_exit(wasOff);

    return value;
}

void Events_clearCounters(void)
{
    bool wasOff = Critical_enter();

    s_highWater     = s_count;
    s_overflowCount = 0U;
    s_postedCount   = 0UL;
    s_droppedCount  = 0U;

    Critical_exit(wasOff);
}

// End of file
