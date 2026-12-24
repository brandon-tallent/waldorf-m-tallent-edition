/* Declarations of firmware 1.11 that src/ uses. */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "label.h"
#include "host_constants.h"
#include "ui.h"
#include "sound.h"
#include "part_record.h"
#include "transfer.h"
#include "dsp_link.h"
#include "micros.h"
#include "storage_api.h"
#include "sound_titles.h"

/* View events: virtual method 5 of the wrapper view and the Store view's enter and leave. */
void part_title_set(void *view) LABEL(part_title_set);

/* Functions of other subsystems the page events call. */
void clock_header_text_build(void *main_view) LABEL(clock_header_text_build);

void main_view_header_draw(void *main_view) LABEL(main_view_header_draw);
