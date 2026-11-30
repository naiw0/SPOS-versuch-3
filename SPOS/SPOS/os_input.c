#include "os_input.h"

#include <avr/io.h>
#include <stdint.h>

/*! \file

Everything that is necessary to get the input from the Buttons in a clean format.

*/

/*!
 *  A simple "Getter"-Function for the Buttons on the evaluation board.\n
 *
 *  \returns The state of the button(s) in the lower bits of the return value.\n
 *  example: 1 Button:  -pushed:   00000001
 *                      -released: 00000000
 *           4 Buttons: 1,3,4 -pushed: 000001101
 *
 */
uint8_t os_getInput(void) {
	volatile uint8_t s1 = (PINC >> 0) & 1;
	volatile uint8_t s2 = (PINC >> 1) & 1;
	volatile uint8_t s3 = (PINC >> 6) & 1;
	volatile uint8_t s4 = (PINC >> 7) & 1;
	volatile uint8_t output =  0x0F & (~(s1 | (s2 << 1) | (s3 << 2) |(s4 << 3)));
	return output;
}

/*!
 *  Initializes DDR and PORT for input
 */
void os_initInput() {
	DDRC &= 0b00111100;
	PORTC |= 0b11000011;
}

/*!
 *  Endless loop as long as at least one button is pressed.
 */
void os_waitForNoInput() {
	while(os_getInput() != 0b00000000) {
	}
}

/*!
 *  Endless loop until at least one button is pressed.
 */
void os_waitForInput() {
	while(os_getInput() == 0b00000000) {
	}
}
