#ifndef PEAK_CALLS_H
#define PEAK_CALLS_H

#include <stddef.h>
#include <stdint.h>

/**
 * Make the same random calls in a large arena, and in one that is as large as
 * the peak, at each of 16 addresses. The program has set chosen_allocator().
 *
 * @param unsigned char *memory
 *   An array of 100,000 bytes.
 * @param uint64_t seed
 *   The seed of the calls, never 0.
 *
 * @return size_t
 *   The number of bytes that were wrong, and of calls that gave no block.
 */
size_t run_calls_in_peak(unsigned char *memory, uint64_t seed);

#endif // PEAK_CALLS_H
