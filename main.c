//#############################################################################
// EEME30001 coursework - A Real-Time Embedded Control System
// Machine status beacon on the LAUNCHXL-F28379D
//
// main.c - start-up and the main loop
//
// How the whole program fits together:
//
//   HARDWARE (never waits for the CPU)
//     ePWM1  makes the 2 kHz pulses on GPIO0, copied to the blue LED.
//     eCAP1  times the real pulses on the pin (the measuring tool).
//
//   INTERRUPTS (short, fixed jobs)
//     Step interrupt, every 5 ms : measure the pulses, check them against
//                                  what was asked (selfcheck.c), write the
//                                  next duty value of the pattern. pattern.c
//     Tick interrupt, every 1 ms : count the uptime, sample the button.
//                                                                  tick.c
//     Interrupts never change the state. They post events.     events.c
//
//   MAIN LOOP (everything slow)
//     Reads keys, takes events from the queue, runs the state machine
//     (fsm.c), prints the screens (ui.c), then lets the CPU sleep until
//     the next interrupt (power.c).
//
// Because the light is timed by hardware and interrupts, the main loop can
// spend milliseconds printing text without the light noticing.
//#############################################################################

#include "driverlib.h"
#include "device.h"
#include "serial.h"
#include "events.h"
#include "tick.h"
#include "button.h"
#include "pwm_out.h"
#include "pwm_meas.h"
#include "pattern.h"
#include "diag.h"
#include "ui.h"
#include "fsm.h"
#include "power.h"

// Queue slots kept free for button and pattern events (D-1 fix). At most
// one button event and one pattern event can be waiting per main-loop
// pass, so 4 leaves double that margin.
#define MAIN_KEY_RESERVE    4U

// Safety net: stop the build if the LaunchPad symbol is missing. Without it
// the TI start-up code assumes a different crystal: the clock runs at half
// speed and the serial pins are the wrong ones.
#ifndef _LAUNCHXL_F28379D
#error "Add _LAUNCHXL_F28379D in Project > Properties > Build > C2000 Compiler > Predefined Symbols"
#endif

void App_init(void);
void App_runOnce(void);

// App_init - everything that happens once, at power-up.
void App_init(void)
{
    // 1. Clock, pins and the interrupt controller (as in every lab).
    Device_init();
    Device_initGPIO();
    Interrupt_initModule();
    Interrupt_initVectorTable();

    // 2. Our own modules. Order matters in two places:
    //    - Events before anything that can post an event.
    //    - PwmOut before PwmMeas and Pattern (they use its pin and timer).
    Events_init();
    Serial_init();
    Button_init();
    PwmOut_init();              // output starts forced off
    PwmMeas_init();
    Tick_init();
    Power_init();               // needs the tick (Tick_getMs)
    Diag_init();
    Pattern_init();

    // 3. Switch interrupts on. From here the tick and step interrupts run.
    //    This is done BEFORE the first screen is printed: printing is slow,
    //    and the interrupts should not have to wait for it.
    EINT;
    ERTM;

    // 4. The user interface and the state machine come last. Fsm_init()
    //    uses all the other modules and prints the first screen.
    Ui_init();
    Fsm_init();
}

// App_runOnce - one pass of the main loop.
void App_runOnce(void)
{
    Event    event;
    char     key;

    // Typed keys become events, like everything else - but only while the
    // queue has room to spare. MAIN_KEY_RESERVE slots are always kept free
    // for the button and the pattern, so a burst of typing or a paste into
    // the terminal is thrown away (and counted) instead of filling the
    // queue and causing a fault. (Fix for defect D-1, 5 Dec 2026.)
    while(Serial_getKey(&key))
    {
        (void)Events_postIfRoom(EVT_KEY, (uint16_t)key, MAIN_KEY_RESERVE);
    }

    // If the queue ever lost an event, that is a fault. It cannot be sent
    // as an event (the queue was full), so it is raised directly.
    if(Events_takeOverflowFlag())
    {
        Fsm_raiseFault(FAULT_QUEUE_OVERFLOW);
    }

    // Give every waiting event to the state machine, oldest first.
    while(Events_get(&event))
    {
        Fsm_handleEvent(&event);
    }

    // Background jobs: red LED, log printing, loop timing.
    Ui_service(Fsm_getState(), Tick_getMs());
    Diag_noteLoopPass();

    // Nothing left to do in this pass: sleep until the next interrupt
    // (at most 1 ms, the tick). See power.h.
    Power_sleep();
}

// main - set up once, then run the loop for ever.
void main(void)
{
    App_init();

    for(;;)
    {
        App_runOnce();
    }
}

// End of file
