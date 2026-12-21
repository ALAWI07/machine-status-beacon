//#############################################################################
// serial.h - text in and out over the USB cable
//
// Uses the SCI-A unit (a UART). On the LaunchPad its pins GPIO42 (transmit)
// and GPIO43 (receive) go to the USB debug chip, which shows up on the PC as
// a serial port. Terminal settings: 115200 baud, 8 data bits, no parity,
// 1 stop bit.
//
// Sending waits until there is room, so a long screen takes real time
// (about 0.09 ms per character). That is fine: sending is done only by the
// main loop, and the light is timed by hardware and interrupts.
//
// Receiving is polled: the hardware keeps up to 16 typed keys in a small
// queue (FIFO) until the main loop asks for them. People type slowly, so
// no receive interrupt is needed.
//#############################################################################

#ifndef SERIAL_H
#define SERIAL_H

#include <stdint.h>
#include <stdbool.h>

#define SERIAL_BAUD     115200UL

// Serial_init - set up the pins and the SCI-A unit.
void Serial_init(void);

// Serial_getKey - fetch one typed key if there is one.
// Returns true and fills *key, or returns false at once if none is waiting.
bool Serial_getKey(char *key);

// Sending. All of these wait until the characters are in the send queue.
void Serial_putChar(char c);
void Serial_print(const char *text);            // text as it is
void Serial_printLine(const char *text);        // text, then a new line
void Serial_newLine(void);
void Serial_printU32(uint32_t value);           // e.g. 12345
void Serial_printFixed(uint32_t value, uint16_t decimals);
                                                // value 20004, decimals 1
                                                // prints "2000.4"

// Serial_getErrorCount - receive errors seen (noise, cable pulled out).
uint16_t Serial_getErrorCount(void);

#endif // SERIAL_H
