/* Start-up of the feature RAM, and the event queue. */
#include <string.h>
#include "feature.h"
#include "event_ring.h"

/* Bounds of FEATURE_RAM (linker script). */
extern "C" uint8_t feature_ram_start[], feature_ram_end[];

void features_init()
{
	memset(feature_ram_start, 0, feature_ram_end - feature_ram_start);
}

void event_post(uint32_t code, uint32_t value, uint32_t type)
{
	post_system_event(code, value, type);
}
