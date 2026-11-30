#ifndef _OS_MEMORY_H
#define _OS_MEMORY_H

#include "os_mem_drivers.h"
#include "os_memheap_drivers.h"
#include "os_scheduler.h"

#include <stdbool.h>
#include <stdint.h>

MemAddr os_malloc(Heap* heap, uint16_t size);

void os_free(Heap* heap, MemAddr addr);

size_t os_getMapSize(Heap const* heap);
size_t os_getUseSize(Heap const* heap);
MemAddr os_getMapStart(Heap const* heap);
MemAddr os_getUseStart(Heap const* heap);

uint16_t os_getChunkSize(Heap const* heap, MemAddr addr);
MemAddr os_getFirstByteOfChunk(Heap const* heap, MemAddr addr); //Hilfsmethode

AllocStrategy os_getAllocationStrategy(Heap const* heap);
void os_setAllocationStrategy(Heap *heap, AllocStrategy allocStrat);

// Hilfsmethoden zum setten und getten von MapEntries
uint8_t os_getMapEntryValue(Heap const* heap, uint16_t index);
uint16_t os_getMapEntry(Heap const* heap, MemAddr addr);
void os_setMapEntry(Heap const* heap, uint16_t index, uint8_t value);

#endif