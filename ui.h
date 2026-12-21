//#############################################################################
// ui.h - what the user sees: the terminal screens and the red status LED
//
// The state machine decides WHAT happens. This module only SHOWS it.
// Keeping the two apart means the wording of a screen can change without
// touching the logic.
//
// Red LED (the board's second LED):
//   IDLE    slow blink, once a second  ("alive, waiting")
//   CONFIG  fast blink                 ("waiting for your choice")
//   RUN     off                        (only the beacon itself is lit)
//   DIAG    off
//   FAULT   on all the time
//#############################################################################

#ifndef UI_H
#define UI_H

#include <stdint.h>
#include <stdbool.h>
#include "fsm.h"

// Ui_init - set up the red LED pin and print the title.
void Ui_init(void);

// Ui_showState - print the screen for a state.
void Ui_showState(State state);

// Ui_showDiag - print the diagnostic screen (in ui_diag.c).
// Ui_printSettings - print settings on one line: "Triangle, 75 %, Fast".
void Ui_showDiag(void);

// Ui_serviceDiag - print the next part of a DIAG screen (true if it did).
// Ui_stopDiag    - drop the rest of a DIAG screen (a new screen is coming).
bool Ui_serviceDiag(void);
void Ui_stopDiag(void);
void Ui_printSettings(const Settings *s);

// Ui_note - print one short line.
void Ui_note(const char *text);

// Ui_startLogPrint - begin printing the one-cycle measurement log.
// The log is long, so it is printed a few lines at a time by Ui_service().
// That way the main loop is never blocked for long.
void Ui_startLogPrint(void);

// Ui_service - call once per pass of the main loop. Updates the red LED
// and prints the next few lines of the log, if one is being printed.
void Ui_service(State state, uint32_t nowMs);

#endif // UI_H
