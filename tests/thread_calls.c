#include <stdint.h>
#include <threads.h>
#include "random_calls.h"
#include "thread_calls.h"

/**
 * The threads.
 */
#define THREAD_COUNT 8

/**
 * The work of one thread.
 */
struct thread_work {

  /**
   * The thread.
   *
   * @var thrd_t thread.
   */
  thrd_t thread;

  /**
   * The seed of its random calls.
   *
   * @var uint64_t seed.
   */
  uint64_t seed;

  /**
   * What run_random_calls() gave.
   *
   * @var size_t wrong_count.
   */
  size_t wrong_count;
};

/**
 * Give each thread its work.
 *
 * @param struct thread_work *works
 *   The work of all threads.
 */
static void prepare_works(struct thread_work *works) {
  for (int i = 0; i < THREAD_COUNT; i++) {
    works[i].seed = (uint64_t)i + 1;
    works[i].wrong_count = 0;
  }
}

/**
 * Make the calls of one thread.
 *
 * @param void *argument
 *   Its struct thread_work.
 *
 * @return int
 *   0.
 */
static int run_thread(void *argument) {
  struct thread_work *work = argument;
  work->wrong_count = run_random_calls(work->seed, 2000, 200);
  return 0;
}

/** {@inheritdoc} */
size_t run_thread_calls(void) {
  struct thread_work works[THREAD_COUNT];
  prepare_works(works);
  int started_count = 0;
  for (int i = 0; i < THREAD_COUNT; i++) {
    int status = thrd_create(&works[i].thread, run_thread, &works[i]);
    if (status != thrd_success) {
      break;
    }
    started_count++;
  }
  size_t wrong_count = (size_t)(THREAD_COUNT - started_count);
  for (int i = 0; i < started_count; i++) {
    int status = thrd_join(works[i].thread, NULL);
    if (status != thrd_success) {
      wrong_count++;
    }
    wrong_count += works[i].wrong_count;
  }
  return wrong_count;
}

/** {@inheritdoc} */
size_t run_calls_in_turn(void) {
  struct thread_work works[THREAD_COUNT];
  prepare_works(works);
  size_t wrong_count = 0;
  for (int i = 0; i < THREAD_COUNT; i++) {
    run_thread(&works[i]);
    wrong_count += works[i].wrong_count;
  }
  return wrong_count;
}
