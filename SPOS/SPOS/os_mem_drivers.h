#ifndef _OS_MEM_DRIVERS_H
#define _OS_MEM_DRIVERS_H

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

#include "defines.h"
#include <inttypes.h>

typedef uint16_t MemAddr;

typedef uint8_t MemValue;

typedef struct {
	MemAddr start;
	uint16_t size;
	void (*init)(void); // Program *init ist das gleiche glaub ich
	MemValue (*read)(MemAddr addr);
	void (*write)(MemAddr addr, MemValue value);
	} MemDriver;

extern MemDriver intSRAM__; // intSRAM__ definiert in .c
#define intSRAM (&intSRAM__)

// Funktionen für SRAM:

void initSRAM(void);
MemValue readSRAM(MemAddr addr);
void writeSRAM(MemAddr addr, MemValue value);

#endif