#include "os_mem_drivers.h"
#include "defines.h"

#include "atmega644constants.h"

#include <avr/io.h>
#include <stdint.h>
#include <stddef.h>

MemDriver intSRAM__ = {
	0x0100, 
	0x1100,
	initSRAM, 
	readSRAM, 
	writeSRAM};

void initSRAM(void) {
	return; // Interner SRAM muss nicht definiert werden ig.
}

MemValue readSRAM(MemAddr addr) {
	return *((MemValue *)addr);
}

void writeSRAM(MemAddr addr, MemValue value) {
	 *((MemValue *)addr) = value;
}
