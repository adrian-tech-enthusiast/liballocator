#ifndef THREAD_CALLS_H
#define THREAD_CALLS_H

#include <stddef.h>

/**
 * Make random calls on eight threads at once.
 *
 * @return size_t
 *   The number of bytes that were wrong, of calls that gave no block, and of
 *   threads that didn't start.
 */
size_t run_thread_calls(void);

/**
 * Make the same calls on one thread, one after the other.
 *
 * @return size_t
 *   The number of bytes that were wrong, and of calls that gave no block.
 */
size_t run_calls_in_turn(void);

#endif // THREAD_CALLS_H
