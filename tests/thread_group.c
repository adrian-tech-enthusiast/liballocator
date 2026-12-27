/**
 * @file thread_group.c
 * @brief Eight threads that run one function at once.
 */

#include "thread_group.h"

/** {@inheritdoc} */
size_t run_on_threads(thrd_start_t function, void *const arguments[THREAD_COUNT]) {
  thrd_t threads[THREAD_COUNT];
  size_t started_count = 0;
  for (size_t i = 0; i < THREAD_COUNT; i++) {
    int status = thrd_create(&threads[started_count], function, arguments[i]);
    if (status == thrd_success) {
      started_count++;
    }
  }
  size_t failed_count = THREAD_COUNT - started_count;
  for (size_t i = 0; i < started_count; i++) {
    int result = 0;
    int status = thrd_join(threads[i], &result);
    if (status != thrd_success || result != 0) {
      failed_count++;
    }
  }
  return failed_count;
}
