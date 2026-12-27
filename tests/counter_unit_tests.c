#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <test.h>
#include "../include/allocator.h"
#include "../include/allocator_counter.h"
#include "chosen_allocator.h"
#include "counter_unit_tests.h"

/**
 * The calls that a test of the failures makes.
 */
#define TRY_COUNT 5

/**
 * Which call has to fail, and what five calls then give.
 */
struct failure_case {

  /**
   * What is tested.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The function that sets the failure.
   *
   * @var void (*fail)(struct allocator_counter *counter, size_t call_number).
   */
  void (*fail)(struct allocator_counter *counter, size_t call_number);

  /**
   * The number it gets.
   *
   * @var size_t call_number.
   */
  size_t call_number;

  /**
   * One letter for each call: 'b' for a block, '-' for none.
   *
   * @var const char *expected.
   */
  const char *expected;
};

/**
 * The failures. They run on one counter, one after the other. So each one also
 * has to take the place of the last one.
 */
static const struct failure_case failure_cases[] = {
  {"the next call fails", allocator_counter_fail_once, 1, "-bbbb"},
  {"the third call fails", allocator_counter_fail_once, 3, "bb-bb"},
  {"the fifth call fails", allocator_counter_fail_once, 5, "bbbb-"},
  {"all calls fail", allocator_counter_fail_from, 1, "-----"},
  {"no call fails, after all did", allocator_counter_fail_once, 0, "bbbbb"},
  {"all calls fail from the third on", allocator_counter_fail_from, 3, "bb---"},
  {"no call fails from the number 0 on", allocator_counter_fail_from, 0, "bbbbb"},
  {"the last number there is", allocator_counter_fail_from, SIZE_MAX, "bbbbb"},
  {"the last number there is, once", allocator_counter_fail_once, SIZE_MAX, "bbbbb"},
};

/**
 * Check both counts.
 *
 * @param const struct allocator_counter *counter
 *   The counter.
 * @param size_t block_count
 *   The blocks that have to be in use.
 * @param size_t call_count
 *   The calls that there have to be.
 * @param const char *name
 *   What is checked.
 *
 * @return int
 *   0 when both are right; otherwise 1.
 */
static int check_counts(const struct allocator_counter *counter, size_t block_count, size_t call_count, const char *name) {
  size_t blocks = allocator_counter_blocks(counter);
  size_t calls = allocator_counter_calls(counter);
  return unit_test_report("the counts", blocks == block_count && calls == call_count, name);
}

/**
 * Start counters that are refused: each one lacks one thing.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_start(void) {
  struct allocator_counter counter;
  const struct allocator *plain = plain_allocator();
  struct allocator without_allocate = *plain;
  without_allocate.allocate = NULL;
  struct allocator without_resize = *plain;
  without_resize.resize = NULL;
  struct allocator without_release = *plain;
  without_release.release = NULL;
  int counter_status = allocator_counter_start(NULL, plain);
  int allocate_status = allocator_counter_start(&counter, &without_allocate);
  int resize_status = allocator_counter_start(&counter, &without_resize);
  int free_status = allocator_counter_start(&counter, &without_release);
  int failure_count = unit_test_report("allocator_counter_start()", counter_status == 1, "no counter is refused");
  failure_count += unit_test_report("allocator_counter_start()", allocate_status == 1, "a source that can't allocate is refused");
  failure_count += unit_test_report("allocator_counter_start()", resize_status == 1, "a source that can't resize is refused");
  failure_count += unit_test_report("allocator_counter_start()", free_status == 1, "a source that can't free is refused");
  return failure_count;
}

/**
 * Count blocks and calls.
 *
 * @param struct allocator_counter *counter
 *   A counter that was just started, and is chosen.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_counts(struct allocator_counter *counter) {
  int failure_count = check_counts(counter, 0, 0, "nothing at the start");
  void *first = allocator_allocate(1, 1);
  void *second = allocator_allocate(1, 1);
  failure_count += check_counts(counter, 2, 2, "two blocks with two calls");
  void *resized = allocator_resize(second, 100, 1);
  failure_count += check_counts(counter, 2, 3, "a new size is a call, and no new block");
  allocator_allocate(0, 1);
  failure_count += check_counts(counter, 2, 3, "a size that is refused is no call");
  allocator_free(first);
  failure_count += check_counts(counter, 1, 3, "one block less, and no call");
  allocator_free(resized);
  allocator_free(NULL);
  failure_count += check_counts(counter, 0, 3, "no block, and NULL isn't one");
  return failure_count;
}

/**
 * Make each call of the table fail.
 *
 * @param struct allocator_counter *counter
 *   The counter, which is chosen and has no block.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_failures(struct allocator_counter *counter) {
  int failure_count = 0;
  size_t case_count = sizeof(failure_cases) / sizeof(failure_cases[0]);
  for (size_t i = 0; i < case_count; i++) {
    const struct failure_case *test = &failure_cases[i];
    char results[TRY_COUNT + 1] = "bbbbb";
    test->fail(counter, test->call_number);
    for (int try_index = 0; try_index < TRY_COUNT; try_index++) {
      void *block = allocator_allocate(8, 1);
      if (block == NULL) {
        results[try_index] = '-';
      }
      allocator_free(block);
    }
    int difference = strcmp(results, test->expected);
    failure_count += unit_test_report("which calls fail", difference == 0, test->name);
  }

  // The last way to end it.
  allocator_counter_fail_from(counter, 1);
  allocator_counter_fail_none(counter);
  void *block = allocator_allocate(8, 1);
  failure_count += unit_test_report("allocator_counter_fail_none()", block != NULL, "no call fails any more");
  allocator_free(block);
  return failure_count;
}

/**
 * Let a new size fail.
 *
 * @param struct allocator_counter *counter
 *   A counter that was just started, and is chosen.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_failing_resize(struct allocator_counter *counter) {
  char *text = allocator_allocate(4, 1);
  if (text == NULL) {
    return unit_test_report("a new size that fails", 0, "a block to resize");
  }
  memcpy(text, "abc", 4);
  allocator_counter_fail_once(counter, 1);
  char *refused = allocator_resize(text, 1000, 1);
  int difference = strcmp(text, "abc");
  int failure_count = unit_test_report("a new size that fails", refused == NULL, "the caller gets NULL");
  failure_count += unit_test_report("a new size that fails", difference == 0, "the old block is as it was");
  failure_count += check_counts(counter, 1, 2, "the call counts, and the block is still in use");
  allocator_free(text);
  return failure_count;
}

/**
 * Allocate three blocks as a program does: when one is missing, free the others
 * and say so.
 *
 * @return int
 *   0 when there were three; otherwise 1.
 */
static int use_three_blocks(void) {
  void *blocks[3] = {NULL, NULL, NULL};
  int status = 0;
  for (int i = 0; i < 3 && status == 0; i++) {
    blocks[i] = allocator_allocate(10, 1);
    if (blocks[i] == NULL) {
      status = 1;
    }
  }
  for (int i = 0; i < 3; i++) {
    allocator_free(blocks[i]);
  }
  return status;
}

/**
 * Let each of three allocations fail in turn.
 *
 * @param struct allocator_counter *counter
 *   The counter, which is chosen and has no block.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_each_in_turn(struct allocator_counter *counter) {
  static const char *names[] = {"the first of three calls", "the second one", "the third one"};
  int failure_count = 0;
  for (size_t i = 0; i < 3; i++) {
    allocator_counter_fail_once(counter, i + 1);
    int once_status = use_three_blocks();
    allocator_counter_fail_from(counter, i + 1);
    int from_status = use_three_blocks();
    size_t block_count = allocator_counter_blocks(counter);
    int is_right = once_status == 1 && from_status == 1 && block_count == 0;
    failure_count += unit_test_report("a failure is reported, and no block is left", is_right, names[i]);
  }
  allocator_counter_fail_once(counter, 4);
  int status = use_three_blocks();
  failure_count += unit_test_report("no failure", status == 0, "the fourth of three calls");
  return failure_count;
}

/**
 * Put a counter on another one, which has no memory at first, and then has.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_failing_source(void) {
  struct allocator_counter source;
  struct allocator_counter counter;
  const struct allocator *plain = plain_allocator();
  int source_status = allocator_counter_start(&source, plain);
  struct allocator source_functions = allocator_counter_functions(&source);
  int counter_status = allocator_counter_start(&counter, &source_functions);
  if (source_status != 0 || counter_status != 0) {
    return unit_test_report("a source without memory", 0, "both counters start");
  }
  struct allocator functions = allocator_counter_functions(&counter);
  choose_allocator(&functions);
  allocator_counter_fail_once(&source, 1);
  void *missing = allocator_allocate(1, 1);
  int failure_count = unit_test_report("a source without memory", missing == NULL, "the caller gets NULL");
  failure_count += check_counts(&counter, 0, 1, "a block that isn't there doesn't count");
  failure_count += check_counts(&source, 0, 1, "the source was asked");

  // Each call has to reach the source with the source's own context.
  void *block = allocator_allocate(1, 1);
  void *resized = allocator_resize(block, 2, 1);
  failure_count += check_counts(&source, 1, 3, "the source has the block, after a new size too");
  allocator_free(resized);
  choose_allocator(NULL);
  failure_count += check_counts(&source, 0, 3, "the source gets the block back");
  failure_count += check_counts(&counter, 0, 3, "and the counter in front has none left");
  return failure_count;
}

/**
 * What a job of the rounds does.
 */
struct round_job {

  /**
   * How many blocks it asks for.
   *
   * @var size_t block_count.
   */
  size_t block_count;

  /**
   * How many more it asks for each time.
   *
   * @var size_t growth.
   */
  size_t growth;

  /**
   * The block that it can do without, counted from 1; 0 for none.
   *
   * @var size_t spare_block.
   */
  size_t spare_block;

  /**
   * The block whose failure it reports without freeing the ones before; 0 for none.
   *
   * @var size_t leaking_block.
   */
  size_t leaking_block;

  /**
   * 1 when it says that there was no memory, whatever happens.
   *
   * @var int is_always_failing.
   */
  int is_always_failing;

  /**
   * 1 when its result is wrong once a block was missing.
   *
   * @var int is_wrong_without_memory.
   */
  int is_wrong_without_memory;

  /**
   * How often it ran.
   *
   * @var size_t run_count.
   */
  size_t run_count;

  /**
   * The blocks, which the test frees when the job left some.
   *
   * @var void *blocks[TRY_COUNT].
   */
  void *blocks[TRY_COUNT];
};

/**
 * Free the blocks of a job.
 *
 * @param struct round_job *job
 *   The job.
 */
static void free_round_blocks(struct round_job *job) {
  for (size_t i = 0; i < TRY_COUNT; i++) {
    allocator_free(job->blocks[i]);
    job->blocks[i] = NULL;
  }
}

/**
 * Do the job of a test: ask for its blocks, stop at the first one that is missing, and
 * free the others.
 *
 * @param void *context
 *   The struct round_job.
 *
 * @return enum allocator_job_result
 *   What the job says about itself.
 */
static enum allocator_job_result play_round_job(void *context) {
  struct round_job *job = context;
  size_t block_count = job->block_count + (job->growth * job->run_count);
  job->run_count++;
  free_round_blocks(job);  // What the round before has left.
  size_t missing_block = 0;
  for (size_t i = 0; i < block_count && missing_block == 0; i++) {
    job->blocks[i] = allocator_allocate(10, 1);
    if (job->blocks[i] == NULL && i + 1 != job->spare_block) {
      missing_block = i + 1;
    }
  }
  if (missing_block == 0 || missing_block != job->leaking_block) {
    free_round_blocks(job);
  }
  if (missing_block > 0 && job->is_wrong_without_memory == 1) {
    return ALLOCATOR_JOB_WRONG;
  }
  if (missing_block > 0 || job->is_always_failing == 1) {
    return ALLOCATOR_JOB_FAILED;
  }
  return ALLOCATOR_JOB_DONE;
}

/**
 * A job, the limit of its rounds, and the report that it has to give.
 */
struct round_case {

  /**
   * What the job does.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The job.
   *
   * @var struct round_job job.
   */
  struct round_job job;

  /**
   * The most rounds.
   *
   * @var size_t most_rounds.
   */
  size_t most_rounds;

  /**
   * The report.
   *
   * @var struct allocator_counter_report expected.
   */
  struct allocator_counter_report expected;

  /**
   * How often the job has to run.
   *
   * @var size_t run_count.
   */
  size_t run_count;
};

/**
 * The jobs. The reports have the requests that failed, the wrong rounds, and the first of
 * them.
 */
static const struct round_case round_cases[] = {
  {"three blocks", {.block_count = 3}, 100, {3, 0, 0}, 4},
  {"three blocks, and just enough rounds", {.block_count = 3}, 4, {3, 0, 0}, 4},
  {"three blocks, and one round too few", {.block_count = 3}, 3, {3, 1, 4}, 3},
  {"no block: its memory comes from elsewhere", {.block_count = 0}, 100, {0, 1, 1}, 1},
  {"no round", {.block_count = 3}, 0, {0, 1, 1}, 0},
  {"it does its work without the second block", {.block_count = 3, .spare_block = 2}, 100, {3, 1, 2}, 4},
  {"it does its work without the second block, and has one round too few", {.block_count = 3, .spare_block = 2}, 3, {3, 2, 2}, 3},
  {"it gives a wrong result without memory", {.block_count = 3, .is_wrong_without_memory = 1}, 100, {3, 3, 1}, 4},
  {"it fails always", {.block_count = 2, .is_always_failing = 1}, 100, {2, 1, 3}, 3},
  {"it fails always, and needs no block", {.is_always_failing = 1}, 100, {0, 1, 1}, 1},
  {"it asks for one block more each time", {.block_count = 1, .growth = 1}, 5, {5, 1, 6}, 5},
  {"it leaves the first block when the second one is missing", {.block_count = 3, .leaking_block = 2}, 100, {3, 1, 2}, 4},
};

/**
 * Let each request of the jobs fail in turn.
 *
 * @param struct allocator_counter *counter
 *   The counter, which is chosen and has no block.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_rounds(struct allocator_counter *counter) {
  int failure_count = 0;
  size_t case_count = sizeof(round_cases) / sizeof(round_cases[0]);
  for (size_t i = 0; i < case_count; i++) {
    const struct round_case *test = &round_cases[i];
    struct round_job job = test->job;

    // A failure that was set before has no part in it, and none stays afterwards.
    allocator_counter_fail_from(counter, 2);
    struct allocator_counter_report report = allocator_counter_fail_each(counter, play_round_job, &job, test->most_rounds);
    void *block = allocator_allocate(1, 1);
    int is_right = report.failed_count == test->expected.failed_count && report.wrong_count == test->expected.wrong_count && report.first_wrong == test->expected.first_wrong;
    failure_count += unit_test_report("allocator_counter_fail_each()", is_right, test->name);
    failure_count += unit_test_report("the number of rounds", job.run_count == test->run_count, test->name);
    failure_count += unit_test_report("no request fails afterwards", block != NULL, test->name);
    allocator_free(block);
    free_round_blocks(&job);
  }
  struct round_job job = {.block_count = 1};
  struct allocator_counter_report without_counter = allocator_counter_fail_each(NULL, play_round_job, &job, 100);
  struct allocator_counter_report without_job = allocator_counter_fail_each(counter, NULL, &job, 100);
  failure_count += unit_test_report("allocator_counter_fail_each()", without_counter.wrong_count == 1 && job.run_count == 0, "no counter is wrong");
  failure_count += unit_test_report("allocator_counter_fail_each()", without_job.wrong_count == 1, "no job is wrong");
  return failure_count;
}

/** {@inheritdoc} */
int run_counter_unit_tests(void) {
  int failure_count = test_start();
  failure_count += test_failing_source();
  struct allocator_counter counter;
  struct allocator_counter resize_counter;
  const struct allocator *plain = plain_allocator();
  int start_status = allocator_counter_start(&counter, plain);
  int resize_start_status = allocator_counter_start(&resize_counter, plain);
  failure_count += unit_test_report("allocator_counter_start()", start_status == 0 && resize_start_status == 0, "a whole source is taken");
  if (failure_count > 0) {
    return EXIT_FAILURE;
  }
  struct allocator functions = allocator_counter_functions(&counter);
  choose_allocator(&functions);
  failure_count += test_counts(&counter);
  failure_count += test_failures(&counter);
  failure_count += test_each_in_turn(&counter);
  failure_count += test_rounds(&counter);
  functions = allocator_counter_functions(&resize_counter);
  choose_allocator(&functions);
  failure_count += test_failing_resize(&resize_counter);
  choose_allocator(NULL);
  if (failure_count > 0) {
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
