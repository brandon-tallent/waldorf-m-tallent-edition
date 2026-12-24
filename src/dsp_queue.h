/* The queues of the DSPs, and what the frames sent so far have left in them. */
#pragma once
#include "feature.h"
#include "dsp_link.h"

/* Every frame passes here before it goes to DSP 0 or 1: holds it back while the queue of the DSP could overflow. */
void dsp_queue_frame(const DspFrame *frame, uint32_t dsp) LABEL(dsp_queue_frame);
/* The DSPs have both wavetables of a part in the form that this engine plays. */
bool dsps_have_wavetables(unsigned part, unsigned engine);
/* The DSPs have this aux output for a part. */
bool dsps_have_aux_out(unsigned part, unsigned aux_out);
/* Every voice plays on the aux output of its part. A voice that goes to another part keeps the output it had until the
   next message about an aux output. */
bool dsps_shifted_aux_out();
