/**
 * @file thread_group.h
 * @brief Eight threads that run one function at once.
 */

#ifndef THREAD_GROUP_H
#define THREAD_GROUP_H

#include <stddef.h>
#include <threads.h>

/**
 * The number of threads.
 */
#define THREAD_COUNT 8

/**
 * Run a function on eight threads at once, and wait until all of them have ended.
 *
 * @param thrd_start_t function
 *   The function.
 * @param void *const arguments[THREAD_COUNT]
 *   What each thread gets.
 *
 * @return size_t
 *   The number of threads that didn't start or didn't end well; 0 when all did.
 */
size_t run_on_threads(thrd_start_t function, void *const arguments[THREAD_COUNT]);

#endif // THREAD_GROUP_H
