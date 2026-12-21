Machine Status Beacon
=====================
EEME30001 coursework. Board: TI LAUNCHXL-F28379D (CPU1 only).

The idea
--------
A status beacon is the light on top of a machine that tells people nearby
what the machine is doing. This project builds the controller for one.

The blue LED is the beacon. It can show three patterns, so that different
machine states look different at a glance. For example:

    Constant    a plain on/off flash   "attention"
    Triangle    an even ramp up/down   "working"
    Breathing   a slow, smooth fade    "standby"

The brightness (25 to 100 %) and the speed (Slow, Medium, Fast) can be set.
You control it from a serial terminal. A push button is optional.

What makes it more than a blinking LED:
  - The 2 kHz PWM is made by hardware, so the timing is exact.
  - The chip measures its own output pin and shows the real frequency and
    duty on a diagnostics screen.
  - It checks itself: if the light should be on but the pin is dead, it
    goes to a FAULT state within about 0.1 s instead of failing silently.
  - The CPU sleeps about 99 % of the time.


Quick start
-----------
1. Import the zip in Code Composer Studio:
   File > Import > CCS Projects > Select archive file. Tick EEME30001_Beacon.
2. Build (hammer), Debug (green bug), Resume (green play).
3. The red LED blinks once a second. The system is in IDLE.
4. Open a serial terminal: View > Terminal > Open a Terminal > Serial Terminal.
   Port: the board's USB serial port. Settings: 115200 baud, 8, None, 1.
5. Click in the terminal and press these keys, one at a time:

       c    open the settings
       g    start the light
       d    show the measured figures
       x    stop

Every command is one key. No Enter is needed. Press ? at any time to print
the current screen again.


Tools used
----------
    Code Composer Studio   12.8.1
    C2000Ware              5.02.00.00
    C2000 compiler         22.6.1.LTS

Two build configurations (right-click project > Build Configurations):

    CPU1_RAM     runs from RAM. Use it for debugging.
    CPU1_FLASH   stored in Flash. The board then starts by itself at power-up.

Both define the symbol _LAUNCHXL_F28379D (Properties > Build > C2000 Compiler
> Predefined Symbols). Do not remove it: without it the chip runs at half
speed.


The five states
---------------
    IDLE     light off             red LED: slow blink
    CONFIG   choose the settings   red LED: fast blink
    RUN      light plays           red LED: off
    DIAG     light plays, figures are printed
    FAULT    light forced off      red LED: on


All keys
--------
In IDLE:
    c        go to CONFIG

In CONFIG:
    a b c    pick Profile, Duty or Rate
    + -      change the picked setting
    g        go: start the light

In RUN:
    d        diagnostics (the light keeps playing)
    c        change settings while the light plays
             (the new pattern starts at the end of the current cycle)

In DIAG:
    d        refresh the figures
    r        back to RUN
    z        set the statistics to zero
    l        log one full cycle: asked and measured duty for every step
    s        CPU sleep on / off

In any state:
    x        stop and go to IDLE (in FAULT: acknowledge the fault)
    ?        print the current screen again

Test keys:
    !        measure the switch-off time, then go to FAULT
    #        (RUN or DIAG) break the output on purpose;
             the self-check should notice and go to FAULT


Settings
--------
    Profile   Constant, Triangle, Breathing
    Duty      25, 50, 75 or 100 %   (the peak brightness)
    Rate      Slow, Medium, Fast

                              Fast      Medium    Slow
    Constant: flashes/second  2         1         0.5
    Triangle, Breathing:
      seconds per cycle       1         2         4


Push button (optional)
----------------------
Connect a button, or two jumper wires, between GPIO16 (J4 pin 33) and GND.
No resistor is needed.

    short press        next state: IDLE > CONFIG > RUN > DIAG > IDLE
    long press (1 s)   stop and go to IDLE (in FAULT: acknowledge)


Pins
----
    GPIO31   blue LED D10: the beacon light
    GPIO34   red LED D9: shows the state
    GPIO0    J4 pin 40: the 2 kHz PWM signal, for a scope
    GPIO16   J4 pin 33: push button, active low
    GPIO42, GPIO43   serial, through the board's USB


Fault codes
-----------
    1   event queue was full
    2   settings not valid
    3   unknown state
    4   test fault (key !)
    5   self-check: the light is not doing what was asked


Source files
------------
    main.c              set-up and the main loop
    fsm.c/.h            the state machine
    events.c/.h         event queue between interrupts and main loop
    pwm_out.c/.h        the 2 kHz PWM, duty, switch-off, LED
    pwm_meas.c/.h       measures the real PWM pin (eCAP)
    pattern.c/.h        plays the pattern, one step every 5 ms
    profiles.c/.h       builds the Constant, Triangle and Breathing tables
    settings.c/.h       the three user settings
    tick.c/.h           1 ms tick and the stopwatch timer
    button.c/.h         push button: debounce, short and long press
    serial.c/.h         serial input and output
    diag.c/.h           statistics and the one-cycle log
    ui.c/.h, ui_diag.c  the terminal screens and the red LED
    selfcheck.c/.h      checks the light against what was asked
    power.c/.h          CPU sleep between interrupts
    critical.h          short sections with interrupts off
    pattern_dma.c       experiment only, see below
    2837xD_*_lnk_cpu1.cmd   memory layout for RAM and Flash
    tools/gen_breathing.py  NOT firmware. A PC script that made the
                        Breathing table in profiles.c. Extra, not built.


DMA experiment
--------------
The delivered build updates the brightness from the CPU (pattern.c).
pattern_dma.c is an experiment that lets the DMA controller do it instead.
It is switched off. To try it, add PATTERN_USE_DMA=1 to Predefined Symbols
and rebuild. In that build there is no cycle log, no self-check and no peak
reading. Remove the symbol to get the delivered build back.
