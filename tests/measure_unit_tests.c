#include <stdatomic.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <threads.h>
#include <test.h>
#include "../include/allocator_arena.h"
#include "../include/allocator_counter.h"
#include "../include/allocator_strict.h"
#include "busy_source.h"
#include "chosen_allocator.h"
#include "measure_unit_tests.h"

/**
 * The blocks of the steps by hand.
 */
#define SLOT_COUNT 3

/**
 * The threads, how many blocks each one asks for, and the size of a block. The limit
 * has room for three of them at once.
 */
#define THREAD_COUNT 8
#define THREAD_STEPS 3000
#define THREAD_BLOCK_SIZE 100
#define THREAD_LIMIT 350

/**
 * One step of a program whose bytes are worked out by hand.
 */
struct step {

  /**
   * Which of the blocks changes.
   *
   * @var size_t slot.
   */
  size_t slot;

  /**
   * Its new size, or 0 to free it.
   *
   * @var size_t size.
   */
  size_t size;

  /**
   * The bytes in use after it.
   *
   * @var size_t bytes.
   */
  size_t bytes;

  /**
   * The peak after it.
   *
   * @var size_t peak.
   */
  size_t peak;
};

/**
 * The steps: 350 bytes are the peak.
 */
static const struct step steps[] = {
  {0, 100, 100, 100},
  {1, 200, 300, 300},
  {0, 0, 200, 300},
  {2, 50, 250, 300},
  {1, 300, 350, 350},
  {1, 10, 60, 350},
  {0, 290, 350, 350},
  {2, 50, 350, 350},
  {2, 0, 300, 350},
  {0, 0, 10, 350},
  {1, 0, 0, 350},
};

/**
 * What the threads share.
 */
struct shared_limit {

  /**
   * Where the blocks come from.
   *
   * @var struct allocator functions.
   */
  struct allocator functions;

  /**
   * The bytes that all threads have.
   *
   * @var atomic_size_t given_bytes.
   */
  atomic_size_t given_bytes;

  /**
   * How many times they had more than the limit.
   *
   * @var atomic_size_t passed_count.
   */
  atomic_size_t passed_count;
};

/**
 * Give a block another size.
 *
 * @param const struct allocator *functions
 *   Where the block comes from.
 * @param void **block
 *   The block, or NULL when there is none yet. It stays as it is when the request
 *   fails.
 * @param size_t size
 *   The new size in bytes, or 0 to free it.
 *
 * @return size_t
 *   1 when the request failed; otherwise 0.
 */
static size_t change_block(const struct allocator *functions, void **block, size_t size) {
  if (size == 0) {
    // There is none when the request for it failed.
    if (*block != NULL) {
      functions->release(*block, functions->context);
    }
    *block = NULL;
    return 0;
  }
  void *new_block = NULL;
  if (*block == NULL) {
    new_block = functions->allocate(size, functions->context);
  } else {
    new_block = functions->resize(*block, size, functions->context);
  }
  if (new_block == NULL) {
    return 1;
  }
  *block = new_block;
  return 0;
}

/**
 * Run the steps.
 *
 * @param struct allocator_counter *counter
 *   A counter that was just started.
 * @param size_t *wrong_count
 *   Gets how many times the bytes or the peak were wrong.
 *
 * @return size_t
 *   How many requests failed.
 */
static size_t run_steps(struct allocator_counter *counter, size_t *wrong_count) {
  struct allocator functions = allocator_counter_functions(counter);
  void *blocks[SLOT_COUNT] = {NULL, NULL, NULL};
  size_t failed_count = 0;
  *wrong_count = 0;
  size_t step_count = sizeof(steps) / sizeof(steps[0]);
  for (size_t i = 0; i < step_count; i++) {
    failed_count += change_block(&functions, &blocks[steps[i].slot], steps[i].size);
    size_t bytes = allocator_counter_bytes(counter);
    size_t peak = allocator_counter_peak(counter);
    *wrong_count += bytes != steps[i].bytes || peak != steps[i].peak;
  }
  return failed_count;
}

/**
 * Compare the bytes and the peak with those by hand. Then set the limit to the peak,
 * and one byte below it.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_by_hand(void) {
  const struct allocator *plain = plain_allocator();
  struct allocator_counter counter;
  size_t wrong_count = 0;

  // A local variable holds anything before its start.
  memset(&counter, 0x5A, sizeof(counter));
  int start_failures = allocator_counter_start_measuring(&counter, plain);
  size_t failed_count = run_steps(&counter, &wrong_count);
  int failure_count = unit_test_report("the bytes and their peak", start_failures == 0 && failed_count == 0 && wrong_count == 0, "as worked out by hand");

  start_failures += allocator_counter_start_measuring(&counter, plain);
  start_failures += allocator_counter_limit_total(&counter, 350);
  failed_count = run_steps(&counter, &wrong_count);
  failure_count += unit_test_report("the limit at the peak", start_failures == 0 && failed_count == 0 && wrong_count == 0, "every request is given");

  // The block of 200 bytes doesn't get its 300. So 300 is the peak, and later there is room.
  start_failures += allocator_counter_start_measuring(&counter, plain);
  start_failures += allocator_counter_limit_total(&counter, 349);
  failed_count = run_steps(&counter, &wrong_count);
  size_t peak = allocator_counter_peak(&counter);
  size_t bytes = allocator_counter_bytes(&counter);
  size_t block_count = allocator_counter_blocks(&counter);
  failure_count += unit_test_report("the limit one byte below the peak", start_failures == 0 && failed_count == 2 && peak <= 349, "the two requests at the peak fail");
  failure_count += unit_test_report("the limit one byte below the peak", bytes == 0 && block_count == 0, "nothing is left");
  return failure_count;
}

/**
 * Give one block several sizes at the limit of the total.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_total_limit(void) {
  const struct allocator *plain = plain_allocator();
  struct allocator_counter counter;
  int start_failures = allocator_counter_start_measuring(&counter, plain);
  struct allocator functions = allocator_counter_functions(&counter);
  start_failures += allocator_counter_limit_total(&counter, 100);
  void *too_large = functions.allocate(101, functions.context);
  void *block = functions.allocate(60, functions.context);
  if (start_failures > 0 || block == NULL) {
    return unit_test_report("the limit for the total", 0, "there is a block");
  }
  void *too_much = functions.allocate(41, functions.context);
  void *resized = functions.resize(block, 101, functions.context);
  size_t bytes = allocator_counter_bytes(&counter);
  int is_refused = too_large == NULL && too_much == NULL && resized == NULL;
  int failure_count = unit_test_report("the limit for the total", is_refused && bytes == 60, "one byte more fails, and the block stays");
  resized = functions.resize(block, 100, functions.context);
  if (resized == NULL) {
    functions.release(block, functions.context);
    return failure_count + unit_test_report("the limit for the total", 0, "a new size at the limit is given");
  }

  // Now more is in use than the limit allows.
  allocator_counter_limit_total(&counter, 10);
  void *smaller = functions.resize(resized, 50, functions.context);
  void *same = NULL;
  void *larger = NULL;
  if (smaller != NULL) {
    same = functions.resize(smaller, 50, functions.context);
  }
  if (same != NULL) {
    larger = functions.resize(same, 51, functions.context);
  }
  void *another = functions.allocate(1, functions.context);
  bytes = allocator_counter_bytes(&counter);
  failure_count += unit_test_report("above the limit", smaller != NULL && same != NULL && bytes == 50, "a block can get smaller, or keep its size");
  failure_count += unit_test_report("above the limit", larger == NULL && another == NULL, "nothing gets larger");
  size_t call_count = allocator_counter_calls(&counter);
  failure_count += unit_test_report("above the limit", call_count == 9, "a request that is refused counts too");

  // Without a limit, the sum still doesn't go round.
  allocator_counter_limit_total(&counter, SIZE_MAX);
  void *huge = functions.allocate(SIZE_MAX - 1, functions.context);
  void *last = functions.allocate(1000, functions.context);
  failure_count += unit_test_report("no limit", huge == NULL && last != NULL, "only a sum above SIZE_MAX fails");
  if (last != NULL) {
    functions.release(last, functions.context);
  }
  functions.release(same, functions.context);
  bytes = allocator_counter_bytes(&counter);
  size_t block_count = allocator_counter_blocks(&counter);
  failure_count += unit_test_report("the limit for the total", bytes == 0 && block_count == 0, "nothing is left");
  return failure_count;
}

/**
 * Set a limit for one block.
 *
 * @param int (*start)(struct allocator_counter *counter, const struct allocator *source)
 *   Starts the counter.
 * @param const char *name
 *   What is tested.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_block_limit(int (*start)(struct allocator_counter *counter, const struct allocator *source), const char *name) {
  const struct allocator *plain = plain_allocator();
  struct allocator_counter counter;
  int start_status = start(&counter, plain);
  struct allocator functions = allocator_counter_functions(&counter);
  allocator_counter_limit_block(&counter, 50);
  void *first = functions.allocate(50, functions.context);
  void *second = functions.allocate(50, functions.context);
  if (start_status != 0 || first == NULL || second == NULL) {
    return unit_test_report("the limit for a block", 0, name);
  }
  void *too_large = functions.allocate(51, functions.context);
  void *too_large_again = functions.resize(first, 51, functions.context);
  int failure_count = unit_test_report("the limit for a block: one byte more fails", too_large == NULL && too_large_again == NULL, name);
  allocator_counter_limit_block(&counter, SIZE_MAX);
  void *larger = functions.resize(first, 51, functions.context);
  failure_count += unit_test_report("the limit for a block: without it, a larger one is given", larger != NULL, name);
  if (larger != NULL) {
    first = larger;
  }
  functions.release(first, functions.context);
  functions.release(second, functions.context);
  return failure_count;
}

/**
 * Ask a counter for bytes that doesn't measure.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_without_measuring(void) {
  const struct allocator *plain = plain_allocator();
  struct allocator_counter counter;
  int refused_status = allocator_counter_start_measuring(NULL, plain);
  int start_status = allocator_counter_start(&counter, plain);
  struct allocator functions = allocator_counter_functions(&counter);
  int limit_status = allocator_counter_limit_total(&counter, 1);
  void *block = functions.allocate(50, functions.context);
  size_t bytes = allocator_counter_bytes(&counter);
  size_t peak = allocator_counter_peak(&counter);
  int failure_count = unit_test_report("allocator_counter_start_measuring()", refused_status == 1, "no counter is refused");
  failure_count += unit_test_report("a counter that doesn't measure", start_status == 0 && limit_status == 1 && block != NULL, "it has no limit for the total");
  failure_count += unit_test_report("a counter that doesn't measure", bytes == SIZE_MAX && peak == SIZE_MAX, "it knows no bytes");
  if (block != NULL) {
    functions.release(block, functions.context);
  }
  return failure_count;
}

/**
 * Measure on a source that has no memory, first for the table, then for a block, then
 * for a new size.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_failing_source(void) {
  const struct allocator *plain = plain_allocator();
  struct allocator_counter source;
  struct allocator_counter counter;
  int start_failures = allocator_counter_start(&source, plain);
  struct allocator source_functions = allocator_counter_functions(&source);
  start_failures += allocator_counter_start_measuring(&counter, &source_functions);
  struct allocator functions = allocator_counter_functions(&counter);
  allocator_counter_fail_once(&source, 1);
  void *without_table = functions.allocate(10, functions.context);
  allocator_counter_fail_once(&source, 2);
  void *without_block = functions.allocate(10, functions.context);
  size_t bytes = allocator_counter_bytes(&counter);
  size_t peak = allocator_counter_peak(&counter);
  size_t left_count = allocator_counter_blocks(&source);
  int is_refused = without_table == NULL && without_block == NULL;
  int failure_count = unit_test_report("a source without memory", start_failures == 0 && is_refused, "there is no block");
  failure_count += unit_test_report("a source without memory", bytes == 0 && peak == 0 && left_count == 0, "nothing is measured or left");

  void *block = functions.allocate(10, functions.context);
  if (block == NULL) {
    return failure_count + 1;
  }
  allocator_counter_fail_once(&source, 1);
  void *resized = functions.resize(block, 20, functions.context);
  bytes = allocator_counter_bytes(&counter);
  peak = allocator_counter_peak(&counter);
  failure_count += unit_test_report("a source without memory", resized == NULL && bytes == 10 && peak == 10, "the old size still counts");
  functions.release(block, functions.context);
  allocator_counter_limit_total(&counter, 10);
  block = functions.allocate(10, functions.context);
  failure_count += unit_test_report("a source without memory", block != NULL, "no byte stays claimed");
  if (block != NULL) {
    functions.release(block, functions.context);
  }
  left_count = allocator_counter_blocks(&source);
  failure_count += unit_test_report("a source without memory", left_count == 0, "nothing is left at the end");
  return failure_count;
}

/**
 * Hand a counter an address that it never gave. Its source has to say what is wrong.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_unknown_block(void) {
  const struct allocator *plain = plain_allocator();
  struct allocator_strict strict;
  struct allocator_counter counter;
  int start_failures = allocator_strict_start(&strict, plain, 0);
  struct allocator strict_functions = allocator_strict_functions(&strict);
  start_failures += allocator_counter_start_measuring(&counter, &strict_functions);
  struct allocator functions = allocator_counter_functions(&counter);
  void *block = functions.allocate(10, functions.context);
  if (start_failures > 0 || block == NULL) {
    return unit_test_report("an address that is no block", 0, "there is a block beside it");
  }
  int number = 0;
  void *resized = functions.resize(&number, 100, functions.context);
  functions.release(&number, functions.context);
  size_t bytes = allocator_counter_bytes(&counter);
  functions.release(block, functions.context);
  size_t mistake_count = allocator_strict_finish(&strict);
  int failure_count = unit_test_report("an address that is no block", mistake_count == 2 && resized == NULL, "the source gets it, and tells it");
  failure_count += unit_test_report("an address that is no block", bytes == 10, "nothing is measured");
  return failure_count;
}

/**
 * Let another thread ask for a block while the source works on the first request. Only
 * one of the two is within the limit.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_two_requests(void) {
  const struct allocator *plain = plain_allocator();
  struct busy_source busy;
  struct allocator_counter counter;
  struct allocator busy_functions = start_busy_source(&busy, plain);
  int start_failures = allocator_counter_start_measuring(&counter, &busy_functions);
  start_failures += allocator_counter_limit_total(&counter, 100);
  struct allocator functions = allocator_counter_functions(&counter);
  busy.front = functions;
  busy.asked_count = 1;
  busy.asked_size = 60;
  void *block = functions.allocate(60, functions.context);
  size_t bytes = allocator_counter_bytes(&counter);
  size_t other_count = free_busy_blocks(&busy);
  if (start_failures > 0 || block == NULL) {
    return unit_test_report("two threads at the limit", 0, "the first one gets its block");
  }
  int failure_count = unit_test_report("two threads at the limit", bytes == 60 && other_count == 0, "a second block is refused");

  // The same for a new size: 90 are claimed, so 11 don't fit.
  busy.asked_count = 1;
  busy.asked_size = 11;
  void *resized = functions.resize(block, 90, functions.context);
  bytes = allocator_counter_bytes(&counter);
  other_count = free_busy_blocks(&busy);
  failure_count += unit_test_report("two threads at the limit", resized != NULL && bytes == 90 && other_count == 0, "a block during a new size is refused");
  if (resized != NULL) {
    block = resized;
  }

  // And for a free: the source doesn't have the 90 back yet.
  busy.asked_count = 1;
  functions.release(block, functions.context);
  other_count = free_busy_blocks(&busy);
  bytes = allocator_counter_bytes(&counter);
  failure_count += unit_test_report("two threads at the limit", other_count == 0, "a block during a free is refused");
  failure_count += unit_test_report("two threads at the limit", bytes == 0, "nothing is left");
  return failure_count;
}

/**
 * Let another thread get the old address of a block at the moment when the source has
 * moved it. An arena gives the first free place, so it is the same address each time.
 *
 * @param int is_giving_back
 *   1 when the other thread frees its block at once; otherwise 0.
 * @param size_t other_bytes
 *   The bytes that it still has after that.
 * @param const char *name
 *   What is tested.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_old_address(int is_giving_back, size_t other_bytes, const char *name) {
  static unsigned char memory[10000];
  struct allocator_arena arena;
  struct busy_source busy;
  struct allocator_counter counter;
  int start_failures = allocator_arena_start(&arena, memory, sizeof(memory));
  struct allocator pieces = allocator_arena_functions(&arena);
  struct allocator busy_functions = start_busy_source(&busy, &pieces);
  start_failures += allocator_counter_start_measuring(&counter, &busy_functions);
  struct allocator functions = allocator_counter_functions(&counter);
  busy.front = functions;
  void *block = functions.allocate(40, functions.context);
  if (start_failures > 0 || block == NULL) {
    return unit_test_report("an old address: there is a block", 0, name);
  }
  uintptr_t old_address = (uintptr_t)block;
  busy.asked_count = 1;
  busy.asked_size = 30;
  busy.is_giving_back = is_giving_back;
  void *resized = functions.resize(block, 70, functions.context);
  size_t bytes = allocator_counter_bytes(&counter);
  int failure_count = unit_test_report("an old address: another thread gets it", busy.last_address == old_address, name);
  failure_count += unit_test_report("an old address: the sizes aren't mixed up", resized != NULL && bytes == 70 + other_bytes, name);
  free_busy_blocks(&busy);
  bytes = allocator_counter_bytes(&counter);
  failure_count += unit_test_report("an old address: the block has its new size", bytes == 70, name);
  if (resized != NULL) {
    functions.release(resized, functions.context);
  }
  bytes = allocator_counter_bytes(&counter);
  failure_count += unit_test_report("an old address: nothing is left", bytes == 0, name);
  return failure_count;
}

/**
 * Let another thread get the address of a block right after its free, twice, and give
 * it back each time.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_freed_address(void) {
  static unsigned char memory[10000];
  struct allocator_arena arena;
  struct busy_source busy;
  struct allocator_counter counter;
  int start_failures = allocator_arena_start(&arena, memory, sizeof(memory));
  struct allocator pieces = allocator_arena_functions(&arena);
  struct allocator busy_functions = start_busy_source(&busy, &pieces);
  start_failures += allocator_counter_start_measuring(&counter, &busy_functions);
  struct allocator functions = allocator_counter_functions(&counter);
  busy.front = functions;
  void *block = functions.allocate(40, functions.context);
  if (start_failures > 0 || block == NULL) {
    return unit_test_report("a freed address", 0, "there is a block");
  }
  uintptr_t freed_address = (uintptr_t)block;
  busy.asked_count = 2;
  busy.asked_size = 50;
  busy.is_giving_back = 1;
  busy.is_late = 1;
  functions.release(block, functions.context);
  size_t bytes = allocator_counter_bytes(&counter);
  size_t peak = allocator_counter_peak(&counter);
  int failure_count = unit_test_report("a freed address", busy.last_address == freed_address, "another thread gets it");

  // The 40 count until the free is done, and each time the 50 come and go.
  failure_count += unit_test_report("a freed address", peak == 90 && bytes == 0, "the sizes aren't mixed up");
  return failure_count;
}

/**
 * Let another thread take every place of the table while the source refuses a new
 * size. The record of the old block still has its place.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_full_table(void) {
  const struct allocator *plain = plain_allocator();
  struct busy_source busy;
  struct allocator_counter small_source;
  struct allocator_counter counter;
  int start_failures = allocator_counter_start(&small_source, plain);
  struct allocator small_functions = allocator_counter_functions(&small_source);
  struct allocator busy_functions = start_busy_source(&busy, &small_functions);
  start_failures += allocator_counter_start_measuring(&counter, &busy_functions);
  struct allocator functions = allocator_counter_functions(&counter);
  busy.front = functions;
  void *block = functions.allocate(10, functions.context);
  if (start_failures > 0 || block == NULL) {
    return unit_test_report("a full table", 0, "there is a block");
  }

  // The first table is there. A larger one is a block that the source doesn't give.
  allocator_counter_limit_block(&small_source, 100);
  busy.asked_count = BUSY_BLOCK_COUNT;
  busy.asked_size = 1;
  busy.is_refusing = 1;
  void *resized = functions.resize(block, 20, functions.context);
  size_t bytes = allocator_counter_bytes(&counter);
  size_t other_count = free_busy_blocks(&busy);
  int is_full = other_count > 0 && other_count < BUSY_BLOCK_COUNT;
  int failure_count = unit_test_report("a full table", resized == NULL && is_full, "another thread gets no more places");
  failure_count += unit_test_report("a full table", bytes == 10 + other_count, "the old block is still measured");
  bytes = allocator_counter_bytes(&counter);
  functions.release(block, functions.context);
  size_t last_bytes = allocator_counter_bytes(&counter);
  size_t left_count = allocator_counter_blocks(&small_source);
  failure_count += unit_test_report("a full table", bytes == 10 && last_bytes == 0 && left_count == 0, "nothing is left");
  return failure_count;
}

/**
 * Ask for blocks and free them, and look at what all threads have together.
 *
 * @param void *argument
 *   The struct shared_limit.
 *
 * @return int
 *   0.
 */
static int use_shared_limit(void *argument) {
  struct shared_limit *shared = argument;
  for (int i = 0; i < THREAD_STEPS; i++) {
    void *block = shared->functions.allocate(THREAD_BLOCK_SIZE, shared->functions.context);
    if (block != NULL) {
      size_t given_bytes = atomic_fetch_add(&shared->given_bytes, THREAD_BLOCK_SIZE) + THREAD_BLOCK_SIZE;
      if (given_bytes > THREAD_LIMIT) {
        atomic_fetch_add(&shared->passed_count, 1);
      }
      atomic_fetch_sub(&shared->given_bytes, THREAD_BLOCK_SIZE);
      shared->functions.release(block, shared->functions.context);
    }
  }
  return 0;
}

/**
 * Let eight threads want more than the limit.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_threads(void) {
  const struct allocator *plain = plain_allocator();
  struct allocator_counter counter;
  struct shared_limit shared;
  int start_failures = allocator_counter_start_measuring(&counter, plain);
  start_failures += allocator_counter_limit_total(&counter, THREAD_LIMIT);
  shared.functions = allocator_counter_functions(&counter);
  atomic_init(&shared.given_bytes, 0);
  atomic_init(&shared.passed_count, 0);
  thrd_t threads[THREAD_COUNT];
  int started_count = 0;
  for (int i = 0; i < THREAD_COUNT; i++) {
    int status = thrd_create(&threads[i], use_shared_limit, &shared);
    if (status != thrd_success) {
      break;
    }
    started_count++;
  }
  for (int i = 0; i < started_count; i++) {
    thrd_join(threads[i], NULL);
  }
  size_t passed_count = atomic_load(&shared.passed_count);
  size_t bytes = allocator_counter_bytes(&counter);
  size_t peak = allocator_counter_peak(&counter);
  int failure_count = unit_test_report("eight threads and a limit", start_failures == 0 && started_count == THREAD_COUNT, "all of them start");
  failure_count += unit_test_report("eight threads and a limit", passed_count == 0 && peak <= THREAD_LIMIT, "the limit is never passed");
  failure_count += unit_test_report("eight threads and a limit", bytes == 0 && peak > 0, "nothing is left");
  return failure_count;
}

/** {@inheritdoc} */
int run_measure_unit_tests(void) {
  int failure_count = test_by_hand();
  failure_count += test_total_limit();
  failure_count += test_block_limit(allocator_counter_start, "a counter that doesn't measure");
  failure_count += test_block_limit(allocator_counter_start_measuring, "a counter that measures");
  failure_count += test_without_measuring();
  failure_count += test_failing_source();
  failure_count += test_unknown_block();
  failure_count += test_two_requests();
  failure_count += test_old_address(0, 30, "it keeps the block");
  failure_count += test_old_address(1, 0, "it frees the block at once");
  failure_count += test_freed_address();
  failure_count += test_full_table();
  failure_count += test_threads();
  if (failure_count > 0) {
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
