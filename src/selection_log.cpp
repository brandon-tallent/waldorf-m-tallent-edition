/* The selection goes to the SD card when it has settled. */
#include "selection_log.h"
#include "micros.h"
#include "storage_files.h"

enum { SETTLE_US = 1000000 };

FEATURE_RAM static uint64_t write_us;	/* 0: nothing to write */
FEATURE_RAM static bool writing;

bool selection_log_later()
{
	if (!writing)
		write_us = micros_since_boot() + SETTLE_US;
	return !writing;
}

void selection_log_check()
{
	if (write_us == 0 || micros_since_boot() < write_us)
		return;
	write_us = 0;
	writing = true;
	sd_write_m_log();
	writing = false;
}
