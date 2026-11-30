#include "os_memory_strategies.h"
#include "os_memory.h"

MemAddr os_memory_firstFit(Heap const* heap, uint16_t size) {
	os_enterCriticalSection();
	uint16_t space = 0;
	
	for(int i = 0; i < heap->useSize; i++) {
		if(os_getMapEntryValue(heap, i) == 0) {
			space++;
			if(space >= size) {
				os_leaveCriticalSection();
				return (heap->useStart + (i - size + 1)); // Gibt Adresse (first usable byte) in use-space zurück
			}
		} else {
			space = 0;
		}
	}
	os_leaveCriticalSection();
	return 0; // Falls nichts gefunden wurde;
}
