#include "os_memory.h"
#include "os_core.h"
#include "os_memory_strategies.h"
#include "util.h"

#include <avr/io.h>
#include <stdint.h>

MemAddr os_malloc(Heap* heap, uint16_t size) {
	os_enterCriticalSection();
	MemAddr fit;
	switch(heap->currentAlloc) { // fit wird mit gewählter AllocationStrategy ausgewählt. := Anfang von freiem Bereich in Use-Speicher
		case(OS_MEM_FIRST):
			fit = os_memory_firstFit(heap, size);
		default:
			fit = os_memory_firstFit(heap, size);
	}
	if(fit == 0) return 0; // Fehler: es wurde kein platz gefunden.
	MemAddr fit_index; // Korrespondierender Index in Map-Bereich
	fit_index = fit - os_getUseStart(heap);
	for(int i=0; i<size; i++) {
		os_setMapEntry(heap, fit_index + i, os_getCurrentProc()); // Hier wahrscheinlich anstatt 0x0_ os_getCurrentProc()
	}
	os_leaveCriticalSection();
	return fit;
}

void os_free(Heap* heap, MemAddr addr) {
	os_enterCriticalSection();
	MemAddr firstByte = os_getFirstByteOfChunk(heap, addr); // Es wird das first Byte, Map Entry #, und Size vom zu-befreienden Chunk herausgefunden.
	MemValue index = os_getMapEntry(heap, firstByte);
	uint16_t size = os_getChunkSize(heap, addr);
	if(os_getMapEntryValue(heap, index) != os_getCurrentProc()) {
		os_error("Falscher Prozess will Zugang"); // Falls MapEntry an stelle von erstem Byte nicht den Signifier für den jetzigen Prozess hat, mach error, hör auf.
		os_leaveCriticalSection();
		return;
	}
	for(int i=0; i<size; i++) {
		os_setMapEntry(heap, index + i, 0); // Alle Map Entries auf frei schreiben.
	}
	os_leaveCriticalSection();
}

size_t os_getMapSize(Heap const* heap) {
	return heap->mapSize;
}

size_t os_getUseSize(Heap const* heap) {
	return heap->useSize;
}

MemAddr os_getMapStart(Heap const* heap) {
	return heap->mapStart;
}

MemAddr os_getUseStart(Heap const* heap) {
	return heap->useStart;
}

uint16_t os_getChunkSize(Heap const* heap, MemAddr addr) {
	MemAddr firstByte = os_getFirstByteOfChunk(heap, addr);
	if(firstByte == 0) return 0;
	MemValue index = os_getMapEntry(heap, firstByte);
	uint16_t res = 1;
	while(os_getMapEntryValue(heap, index+1) == 0x0F) {
		res++;
		index++;
	}
	return res;
}

MemAddr os_getFirstByteOfChunk(Heap const* heap, MemAddr addr) {
	uint16_t mapIndex = os_getMapEntry(heap, addr);
	MemValue indexValue = os_getMapEntryValue(heap, mapIndex); // indexValue wird auf den Wert im Map-Frame[mapIndex] gesetzt
	while(indexValue != 0) { // Safeguard falls der Chunk falsch gebaut ist oder man nicht in einem Chunk ist
		if(indexValue == 0x0F) {
			mapIndex--;
		} else { // Kein else if mit ownership check weil nicht sein muss hier: if(indexValue == os_getCurrentProc())
			return (os_getUseStart(heap) + mapIndex);
		}
		indexValue = os_getMapEntryValue(heap, mapIndex);
	}
	return 0; // Falls man nicht in einem chunk ist
}

AllocStrategy os_getAllocationStrategy(Heap const* heap) {
	return heap->currentAlloc;
}

void os_setAllocationStrategy(Heap *heap, AllocStrategy allocStrat) {
	heap->currentAlloc = allocStrat;
}

uint8_t os_getMapEntryValue(Heap const* heap, uint16_t index) {
	if(index > (os_getUseSize(heap) / 2)) return 0; // Index nicht in map-space
	MemValue b = heap->driver->read(heap->mapStart + (index / 2));
	if(index & 1) {		// Falls index ungerade ist:
		return (b&0x0F); // return Low-Nibble
		} else {			// Falls index gerade ist:
		return (b >> 4); // return High-Nibble
	}
}

uint16_t os_getMapEntry(Heap const* heap, MemAddr addr) {
	if(addr >= os_getUseStart(heap) && addr < os_getUseStart(heap) + os_getUseSize(heap))
	return 0; // addresse nicht in use-space
	return (addr - os_getUseStart(heap)); // Gibt den Index zurück
}

void os_setMapEntry(Heap const* heap, uint16_t index, uint8_t value) {
	MemAddr addr = heap->mapStart + (index / 2);
	MemValue b = heap->driver->read(addr); // Byte wird geladen, ein nibble davon soll verändert werden.
	
	if (index & 1) {
		b = (b & 0xF0) | (value & 0x0F);          // Low-Nibble wird gesetzt, High-Nibble bleibt so
		} else {
		b = (b & 0x0F) | ((value & 0x0F) << 4);   // High gesetzt, Low bleibt
	}
	
	heap->driver->write(addr, b); // geändertes Byte wird auf adresse geschrieben
}