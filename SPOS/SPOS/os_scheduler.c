/*! \file
 *  \brief Scheduling module for the OS.
 *
 * Contains everything needed to realise the scheduling between multiple processes.
 * Also contains functions to start the execution of programs.
 *
 *  \author Lehrstuhl Informatik 11 - RWTH Aachen
 */

#include "os_scheduler.h"

#include "lcd.h"
#include "os_core.h"
#include "os_input.h"
#include "os_memheap_drivers.h"
#include "os_memory.h"
#include "os_scheduling_strategies.h"
#include "os_taskman.h"
#include "util.h"

#include <avr/interrupt.h>
#include <stdbool.h>
//----------------------------------------------------------------------------
// Private Types
//----------------------------------------------------------------------------

//----------------------------------------------------------------------------
// Globals
//----------------------------------------------------------------------------

//! Array of states for every possible process
Process os_processes[MAX_NUMBER_OF_PROCESSES];

//! Index of process that is currently executed (default: idle)
ProcessID currentProc;

//----------------------------------------------------------------------------
// Private variables
//----------------------------------------------------------------------------

//! Currently active scheduling strategy
SchedulingStrategy currentStrat;

//! Count of currently nested critical sections
uint8_t criticalSectionCount;

//----------------------------------------------------------------------------
// Private function declarations
//----------------------------------------------------------------------------

//! ISR for timer compare match (scheduler)
ISR(TIMER2_COMPA_vect)
__attribute__((naked));

//----------------------------------------------------------------------------
// Function definitions
//----------------------------------------------------------------------------

// ! Kill Process
bool os_kill(ProcessID pid) {
	if(pid == 0) return false;
	if(pid >= MAX_NUMBER_OF_PROCESSES) return false; // Falls pid nicht 1-7, fehler
	
	os_enterCriticalSection();
	if(os_processes[pid].state == OS_PS_UNUSED) { // Falls prozess schon unused ist, fehler
		os_leaveCriticalSection();
		return false;
	}
	
	os_processes[pid].state = OS_PS_UNUSED; // zu-killender Prozess auf unused stellen.
	
	if(pid == os_getCurrentProc()) { // Falls killender Prozess gerade läuft, verlasse alle Critical Sections und warte für ISR
		os_leaveCriticalSection();
		criticalSectionCount = 0;
		while(1) {} 
	} // Falls nicht: ez
	
	os_leaveCriticalSection();
	return true;
}

void os_dispatcher(void) {
	ProcessID pid = os_getCurrentProc();
	Program *program = os_processes[pid].program; // Finde current pid und program aus current process
	program(); // Lauf besagtes Programm
	
	os_kill(pid); // Falls Programm fertig ist, kill Programm
}

/*!
 *  Timer interrupt that implements our scheduler. Execution of the running
 *  process is suspended and the context saved to the stack. Then the periphery
 *  is scanned for any input events. If everything is in order, the next process
 *  for execution is derived with an exchangeable strategy. Finally the
 *  scheduler restores the next process for execution and releases control over
 *  the processor to that process.
 */
ISR(TIMER2_COMPA_vect) {
	saveContext();
	os_processes[currentProc].sp.as_int = SP;
	os_processes[currentProc].state = OS_PS_READY; // Vorheriger Prozess: Pointer gespeichert und READY gesetzt
	
	SP = BOTTOM_OF_ISR_STACK; // Stackpointer auf den Scheduler Stack gesetzt
	
	os_taskManager();
	
	os_processes[currentProc].checksum = os_getStackChecksum(currentProc); // Update und Speicher Checksum
	
	currentProc = os_runScheduler(os_processes, currentProc); // neuer current process wird mit dem selected scheduler gewählt.
	
	if(os_processes[currentProc].checksum != os_getStackChecksum(currentProc)) os_error("Checksum doesnt match.");
	
	os_processes[currentProc].state = OS_PS_RUNNING; // Nächster Prozess: Pointer gesetzt und RUNNING gesetzt
	SP = os_processes[currentProc].sp.as_int;
	restoreContext();
}

ProcessID os_runScheduler(Process processes[], ProcessID current) {
	// return os_Scheduler_Even(processes, current);
	switch(os_getSchedulingStrategy()) {
		case(OS_SS_EVEN):
			return os_Scheduler_Even(processes, current);
		case(OS_SS_RANDOM):
			return os_Scheduler_Random(processes,current);
		case(OS_SS_ROUND_ROBIN):
			return os_Scheduler_RoundRobin(processes,current);
		case(OS_SS_RUN_TO_COMPLETION):
			return os_Scheduler_RunToCompletion(processes,current);
		case(OS_SS_INACTIVE_AGING):
			return os_Scheduler_InactiveAging(processes,current);
		default:
			return os_Scheduler_Even(processes, current);
	}
}

void os_taskManager(void) {
	if(os_getInput() == 0b00001001) {
		os_waitForNoInput();
		os_taskManMain();
	};
}

/*!
 *  This is the idle program. The idle process owns all the memory
 *  and processor time no other process wants to have.
 */
void idle(void){
	while(1) {
		lcd_writeChar('.');
		delayMs(DEFAULT_OUTPUT_DELAY);
	}
}

/*!
 *  This function is used to register the given program for execution.
 *  A stack will be provided if the process limit has not yet been reached.
 *  This function is multitasking safe. That means that programs can repost
 *  themselves, simulating TinyOS 2 scheduling (just kick off interrupts ;) ).
 *
 *  \param program  The function of the program to start.
 *  \param priority A priority ranging 0..255 for the new process:
 *                   - 0 means least favourable
 *                   - 255 means most favourable
 *                  Note that the priority may be ignored by certain scheduling
 *                  strategies.
 *  \return The index of the new process or INVALID_PROCESS as specified in
 *          defines.h on failure
 */
ProcessID os_exec(Program *program, Priority priority) {
	os_enterCriticalSection();
	if((program == NULL)) {
		os_leaveCriticalSection();
		return INVALID_PROCESS;
	}
	for(uint8_t i = 0; i<8; i++) {
		if(os_processes[i].state == OS_PS_UNUSED) {
			StackPointer stackp;
			
			stackp.as_int = PROCESS_STACK_BOTTOM(i); // Stackpointer initialisiert mit höchster adresse des Prozessstacks
			*(stackp.as_ptr) = (uint8_t)((uint16_t)os_dispatcher & 0xFF); // Low-Byte wird auf Keller (eigentlich Deckel hier) vom Stack geschrieben.
			stackp.as_ptr--; // Stack Pointer wird dekrementiert
			
			*(stackp.as_ptr) = (uint8_t)((uint16_t)os_dispatcher >> 8); // High-Byte wird auf Deckel-1 vom Stack geschrieben.
			stackp.as_ptr--; // Stack Pointer wird dekrementiert
			
			for(uint8_t j = 0; j<33; j++) { // 33 0-bytes schreiben
				*(stackp.as_ptr) = 0;
				stackp.as_ptr--;
			}
			
			Process newProcess = {program, OS_PS_READY, priority, stackp, 0}; // process erstellen
			os_processes[i] = newProcess;
			os_processes[i].checksum = os_getStackChecksum(i); 
			os_leaveCriticalSection();
			return i;
		}
	}
	os_leaveCriticalSection();
	return INVALID_PROCESS;
}

/*!
 *  If all processes have been registered for execution, the OS calls this
 *  function to start the idle program and the concurrent execution of the
 *  applications.
 */
void os_startScheduler(void) {
	currentProc = 0;
	os_processes[0].state = OS_PS_RUNNING;
	SP = os_processes[0].sp.as_int;
	restoreContext();
}

/*!
 *  In order for the Scheduler to work properly, it must have the chance to
 *  initialize its internal data-structures and register.
 */
void os_initScheduler(void){
	for(uint8_t i = 0; i < 8; i++) {
		os_processes[i].state = OS_PS_UNUSED;
	}
	os_exec(idle, DEFAULT_PRIORITY);
	struct program_linked_list_node *node = autostart_head;
	while(node != NULL) {
		os_exec(node->program, DEFAULT_PRIORITY);
		node = node->next;
	}
}

/*!
 *  A simple getter for the slot of a specific process.
 *
 *  \param pid The processID of the process to be handled
 *  \return A pointer to the memory of the process at position pid in the os_processes array.
 */
Process *os_getProcessSlot(ProcessID pid) {
    return os_processes + pid;
}

/*!
 *  A simple getter to retrieve the currently active process.
 *
 *  \return The process id of the currently active process.
 */
ProcessID os_getCurrentProc(void) {
	return currentProc;
}

/*!
 *  Sets the current scheduling strategy.
 *
 *  \param strategy The strategy that will be used after the function finishes.
 */
void os_setSchedulingStrategy(SchedulingStrategy strategy){
	currentStrat = strategy;
	os_resetSchedulingInformation(strategy);
}

/*!
 *  This is a getter for retrieving the current scheduling strategy.
 *
 *  \return The current scheduling strategy.
 */
SchedulingStrategy os_getSchedulingStrategy(void) {
	return currentStrat;
}

/*!
 *  Enters a critical code section by disabling the scheduler if needed.
 *  This function stores the nesting depth of critical sections of the current
 *  process (e.g. if a function with a critical section is called from another
 *  critical section) to ensure correct behaviour when leaving the section.
 *  This function supports up to 255 nested critical sections.
 */
void os_enterCriticalSection(void) {
	uint8_t oldsreg = SREG & (1 << 7); // Interrupt-Bit merken
	SREG &= ~(1 << 7); // Interrupt-Bit auf 0 setzen
	
	if(criticalSectionCount == 255) {
		os_error("Critical Section Overflow");
		return;
	}
	criticalSectionCount++; // Man geht Schachtel tiefer in den critical sections
	TIMSK2 &= ~(1 << 1); // OCIE2A ist die Stelle (1) im Register TIMSK2. OCIE2A = 0 bedeutet: kein Timer-Interrupt
	
	SREG |= oldsreg;
}

/*!
 *  Leaves a critical code section by enabling the scheduler if needed.
 *  This function utilizes the nesting depth of critical sections
 *  stored by os_enterCriticalSection to check if the scheduler
 *  has to be reactivated.
 */
void os_leaveCriticalSection(void){
	uint8_t oldsreg = SREG & (1 << 7); // Interrupt-Bit merken
	SREG &= ~(1 << 7); // Interrupt-Bit auf 0 setzen
	if(criticalSectionCount == 0) {
		os_error("Negative Critical Sections"); // Falls man in gar keiner critical section ist, wird ein error ausgegeben.
		return;
	}
	criticalSectionCount--; // Man geht aus einer Schachtel raus in den critical sections
	if(criticalSectionCount == 0) TIMSK2 |= (1 << OCIE2A); // OCIE2A ist die Stelle (1) im Register TIMSK2. OCIE2A = 1 bedeutet: Timer-Interrupts an.
	// Oberes passiert nur wenn man aus allen critical sections raus ist.

	SREG |= oldsreg;
}

/*!
 *  Calculates the checksum of the stack for a certain process.
 *
 *  \param pid The ID of the process for which the stack's checksum has to be calculated.
 *  \return The checksum of the pid'th stack.
 */
StackChecksum os_getStackChecksum(ProcessID pid) {
	StackChecksum checksum = 0;
	StackPointer sp;
	sp.as_int = PROCESS_STACK_BOTTOM(pid);
	while(sp.as_ptr != os_processes[pid].sp.as_ptr) {
		checksum ^= *sp.as_ptr;
		sp.as_ptr--;
	}
    return checksum;
}
