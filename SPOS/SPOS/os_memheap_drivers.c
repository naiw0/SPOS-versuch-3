#include "os_memheap_drivers.h"
#include "defines.h"
#include "os_memory_strategies.h"
#include <avr/pgmspace.h>

static const char heapName[] PROGMEM = "internal heap";

#define HEAP_START (0x100 + HEAPOFFSET)
#define HEAP_END (RAMEND - PROCESS_STACK_BOTTOM(7))
#define HEAP_SIZE (HEAP_END - HEAP_START +1)
#define MAP_SIZE (HEAP_SIZE / 3)
#define USE_SIZE (MAP_SIZE * 2)
#define USE_START (HEAP_START + MAP_SIZE)

static Heap *const heaps[] = {intHeap};

Heap intHeap__ = {
	intSRAM,
	HEAP_START,
	MAP_SIZE,
	USE_START,
	USE_SIZE,
	OS_MEM_FIRST, // replace with getter
	heapName
};



void os_initHeaps(void) {
	for(int i=0; i < os_getHeapListLength(); i++) {
		Heap *currentHeap = os_lookupHeap(i); // get Heap[i]
		currentHeap->driver->init(); // mach init() auf Heap[i]
		for(MemAddr a = currentHeap->mapStart; a < currentHeap->useStart; a++) { // Gehe mit pointer a von mapStart zu mapEnde und mach alles zu 0x00
			currentHeap->driver->write(a, 0x00);
		}
	}
}

uint8_t os_getHeapListLength(void) {
	return sizeof(heaps) / sizeof(heaps[0]);
}

Heap *os_lookupHeap(uint8_t i) {
	return heaps[i];
}
