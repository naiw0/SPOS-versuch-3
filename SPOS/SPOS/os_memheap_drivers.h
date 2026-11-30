#ifndef OS_MEMHEAP_DRIVERS_H_
#define OS_MEMHEAP_DRIVERS_H_

#include "os_mem_drivers.h"
#include <stddef.h>

typedef enum {
	OS_MEM_FIRST,
	OS_MEM_NEXT,
	OS_MEM_BEST,
	OS_MEM_WORST
} AllocStrategy;

typedef struct {
	MemDriver *driver;
	MemAddr mapStart;
	uint16_t mapSize;
	MemAddr useStart;
	uint16_t useSize;
	AllocStrategy currentAlloc;
	char const *name;
	} Heap;

extern Heap intHeap__;
#define intHeap (&intHeap__)

void os_initHeaps(void);
uint8_t os_getHeapListLength(void);
Heap *os_lookupHeap(uint8_t n);

#endif /* OS_MEMHEAP_DRIVERS_H_ */