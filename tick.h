//#############################################################################
// tick.h - the system's two clocks
//
//   1. The TICK: CPU Timer 0 interrupts once every millisecond. It counts
//      the uptime and samples the push button.
//
//   2. The STOPWATCH: CPU Timer 2 just runs, with no interrupt. Code reads
//      it before and after something to time it. One count = 5 ns.
//
// (CPU Timer 1 is not used.)
//#############################################################################

#ifndef TICK_H
#define TICK_H

#include <stdint.h>

// How many ticks per second.
#define TICK_HZ             1000UL

// One stopwatch count, in nanoseconds (SYSCLK = 200 MHz).
#define TICK_STAMP_NS       5UL

// Tick_init - set up both timers and register the tick interrupt.
// Interrupts must be switched on afterwards (EINT) for the tick to run.
void Tick_init(void);

// Tick_getMs - milliseconds since start-up.
uint32_t Tick_getMs(void);

// Tick_stamp - the stopwatch value right now.
// The stopwatch counts DOWN, so use Tick_elapsed() to get a duration.
uint32_t Tick_stamp(void);

// Tick_elapsed - stopwatch counts between an earlier stamp and a later one.
// Correct even when the stopwatch wrapped round in between (it wraps about
// every 21 seconds), as long as the real time was shorter than that.
uint32_t Tick_elapsed(uint32_t earlierStamp, uint32_t laterStamp);

// Tick_getLongestIsrCounts - longest run time of the tick interrupt so far,
// in stopwatch counts. Tick_clearLongestIsr() sets it back to zero.
uint16_t Tick_getLongestIsrCounts(void);
void     Tick_clearLongestIsr(void);

#endif // TICK_H
