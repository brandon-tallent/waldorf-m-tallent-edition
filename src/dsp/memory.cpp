/* memset() of 1.11 stores a byte at a time, and the oscillators clear four buffers with it in each voice and block. */
#include <stddef.h>
#include "label.h"

extern "C" __attribute__((optimize("no-tree-loop-distribute-patterns"))) void *memset(void *to, int value, size_t bytes)
{
	unsigned char *p = static_cast<unsigned char *>(to), *const end = p + bytes;
	const unsigned word = static_cast<unsigned char>(value) * 0x01010101u;

	while (p != end && reinterpret_cast<unsigned>(p) % sizeof word != 0)
		*p++ = word;
	for (; static_cast<size_t>(end - p) >= 4 * sizeof word; p += 4 * sizeof word) {
		unsigned *w = reinterpret_cast<unsigned *>(p);

		w[0] = word, w[1] = word, w[2] = word, w[3] = word;
	}
	while (p != end)
		*p++ = word;
	return to;
}
