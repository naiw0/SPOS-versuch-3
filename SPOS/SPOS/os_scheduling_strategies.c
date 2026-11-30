/*! \file

Scheduling strategies used by the Interrupt Service RoutineA from Timer 2 (in scheduler.c)
to determine which process may continue its execution next.

The file contains five strategies:
-even
-random
-round-robin
-inactive-aging
-run-to-completion
*/

#include "os_scheduling_strategies.h"
#include "os_process.h"

#include "defines.h"

#include <stdlib.h>
#include <stdbool.h>


SchedulingInformation schedulingInfo;

/*!
 *  Reset the scheduling information for a specific strategy
 *  This is only relevant for RoundRobin and InactiveAging
 *  and is done when the strategy is changed through os_setSchedulingStrategy
 *
 *  \param strategy  The strategy to reset information for
 */
void os_resetSchedulingInformation(SchedulingStrategy strategy) {
    switch(strategy) {
		case (OS_SS_ROUND_ROBIN):
			;
			Process currentP = *os_getProcessSlot(os_getCurrentProc());
			if(os_getCurrentProc() == 0) {
				schedulingInfo.timeSlice = 0; // Debug Code der vielleicht unnötig ist
			} else {
				schedulingInfo.timeSlice = currentP.priority - 1; // Nötig: - 1 weil der Prozess ja schon ausgeführt wird gerade.
			}

		case (OS_SS_INACTIVE_AGING):
			for(int i=0; i<8; i++) {
				schedulingInfo.age[i] = 0;
			}
		default:
			return;
	}
}

/*!
 *  Reset the scheduling information for a specific process slot
 *  This is necessary when a new process is started to clear out any
 *  leftover data from a process that previously occupied that slot
 *
 *  \param id  The process slot to erase state for
 */
void os_resetProcessSchedulingInformation(ProcessID id) {
	schedulingInfo.age[id] = 0;
}

/*!
 *  This function implements the even strategy. Every process gets the same
 *  amount of processing time and is rescheduled after each scheduler call
 *  if there are other processes running other than the idle process.
 *  The idle process is executed if no other process is ready for execution
 *
 *  \param processes An array holding the processes to choose the next process from.
 *  \param current The id of the current process.
 *  \return The next process to be executed determined on the basis of the even strategy.
 */
ProcessID os_Scheduler_Even(const Process processes[], ProcessID current) {
	for(int i = 1; i < MAX_NUMBER_OF_PROCESSES; i++) { // Schleife l�uft MAX_PROCESSES - 1 mal. Jeder Prozess ausser 0 wird gechecked.
		current = (current + 1) % 8; // current++ aber mod8 applien
		if(current == 0) current++; // falls 0, wird zu 1
		if(processes[current].state == OS_PS_READY) {
			return current; // READY prozess gefunden
		}
	}
    return 0; // Es wurde kein READY zustand gefunden. return 0 (idle)
}

/*!
 *  This function implements the random strategy. The next process is chosen based on
 *  the result of a pseudo random number generator.
 *
 *  \param processes An array holding the processes to choose the next process from.
 *  \param current The id of the current process.
 *  \return The next process to be executed determined on the basis of the random strategy.
 */
ProcessID os_Scheduler_Random(const Process processes[], ProcessID current) {
	volatile uint8_t available = 0;
	for(int i=1; i<MAX_NUMBER_OF_PROCESSES; i++) {
		if(processes[i].state == OS_PS_READY) available++; // anzahl von READY Prozessen aufz�hlen damit man sp�ter dadurch teilen kann
	}
	if(available == 0) return 0; // wenn keine Prozesse READY sind, abbrechen und 0 (idle) zur�ckgeben
	
	volatile int rng = rand() % available;
	
	for( uint8_t i = 1; i < MAX_NUMBER_OF_PROCESSES; i++) {
		if( processes[i].state == OS_PS_READY ) {
			if(rng == 0) return i;
			rng--;
		}
	}
	return 0; // sollte nicht auftreten
}

/*!
 *  This function implements the round-robin strategy. In this strategy, process priorities
 *  are considered when choosing the next process. A process stays active as long its time slice
 *  does not reach zero. This time slice is initialized with the priority of each specific process
 *  and decremented each time this function is called. If the time slice reaches zero, the even
 *  strategy is used to determine the next process to run.
 *
 *  \param processes An array holding the processes to choose the next process from.
 *  \param current The id of the current process.
 *  \return The next process to be executed determined on the basis of the round robin strategy.
 */
ProcessID os_Scheduler_RoundRobin(const Process processes[], ProcessID current) {
    if(schedulingInfo.timeSlice > 0 && processes[current].state == OS_PS_READY) {
		schedulingInfo.timeSlice--;
		return current;
	} else {
		current = os_Scheduler_Even(processes, current);
		if(current == 0) return 0;
		schedulingInfo.timeSlice = processes[current].priority;
		return os_Scheduler_RoundRobin(processes, current);
	}
}

/*!
 *  This function realizes the inactive-aging strategy. In this strategy a process specific integer ("the age") is used to determine
 *  which process will be chosen. At first, the age of every waiting process is increased by its priority. After that the oldest
 *  process is chosen. If the oldest process is not distinct, the one with the highest priority is chosen. If this is not distinct
 *  as well, the one with the lower ProcessID is chosen. Before actually returning the ProcessID, the age of the process who
 *  is to be returned is reset to 0.
 *
 *  \param processes An array holding the processes to choose the next process from.
 *  \param current The id of the current process.
 *  \return The next process to be executed, determined based on the inactive-aging strategy.
 */
ProcessID os_Scheduler_InactiveAging(const Process processes[], ProcessID current) {
    for(int i=1; i<8; i++) { // Alle READY Prozesse 1 mal agen
		if(processes[i].state == OS_PS_READY) schedulingInfo.age[i] += processes[i].priority;
	}
	ProcessID max = 1;
	for(int i=2; i<8; i++) { // Prozess mit maximalem age finden
		if( schedulingInfo.age[max] <= schedulingInfo.age[i] ) max = i;
	}
	if(processes[max].state != OS_PS_READY) return 0; // Falls kein passender Prozess gefunden wurde (Alle nicht READY Prozesse sollten age 0 haben)
	os_resetProcessSchedulingInformation(max);
	return max;
}

/*!
 *  This function realizes the run-to-completion strategy.
 *  As long as the process that has run before is still ready, it is returned again.
 *  If  it is not ready, the even strategy is used to determine the process to be returned
 *
 *  \param processes An array holding the processes to choose the next process from.
 *  \param current The id of the current process.
 *  \return The next process to be executed, determined based on the run-to-completion strategy.
 */
ProcessID os_Scheduler_RunToCompletion(const Process processes[], ProcessID current) {
    if(processes[current].state == OS_PS_READY) return current;
	else return os_Scheduler_Even(processes, current);
}
