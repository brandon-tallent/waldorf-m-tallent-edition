/* The microsecond clock. */
#include "micros.h"

/* SysTick has the lowest priority, so it can wrap while its interrupt waits: 1.11 was then 1 ms behind. That moved
   the time stamps of MIDI Clock, and with them the tempo of a slaved arpeggiator or LFO. getClockCycles counts the
   tick that waits. */
uint64_t micros_since_boot()
{
	return micros_since_boot_inline();
}
