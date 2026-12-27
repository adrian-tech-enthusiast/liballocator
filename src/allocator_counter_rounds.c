/**
 * @file allocator_counter_rounds.c
 * @brief Run a job once for each of its requests, and let this request fail. The counter that
 *   refuses it is in allocator_counter.c.
 */

#include "../include/allocator_counter.h"

/**
 * What each round of allocator_counter_fail_each() needs.
 */
struct counter_run {

  /**
   * The counter.
   *
   * @var struct allocator_counter *counter.
   */
  struct allocator_counter *counter;

  /**
   * The job.
   *
   * @var allocator_job_function job.
   */
  allocator_job_function job;

  /**
   * What the job gets.
   *
   * @var void *context.
   */
  void *context;

  /**
   * How many blocks were in use before the first round.
   *
   * @var size_t first_block_count.
   */
  size_t first_block_count;
};

/**
 * What one round of allocator_counter_fail_each() has shown.
 */
struct counter_round {

  /**
   * 1 when the job made the request that had to fail; 0 when it made fewer.
   *
   * @var int has_failed.
   */
  int has_failed;

  /**
   * 1 when the job said so, and freed all its blocks; otherwise 0.
   *
   * @var int is_right.
   */
  int is_right;
};

/**
 * Tell whether the blocks in use are right after a round.
 *
 * @param const struct counter_run *run
 *   The run.
 * @param size_t blocks_before
 *   How many there were before the round.
 *
 * @return int
 *   1 when they are; otherwise 0: the job left a block, or it freed one twice.
 */
static int run_has_right_blocks(const struct counter_run *run, size_t blocks_before) {
  size_t block_count = allocator_counter_blocks(run->counter);

  // A round may free what an earlier one has left, but nothing from before the run.
  return block_count <= blocks_before && block_count >= run->first_block_count;
}

/**
 * Run a job once, while one of its requests fails.
 *
 * @param const struct counter_run *run
 *   The run.
 * @param size_t request
 *   The number of the request, from 1.
 *
 * @return struct counter_round
 *   What the round has shown.
 */
static struct counter_round run_play_round(const struct counter_run *run, size_t request) {
  size_t calls_before = allocator_counter_calls(run->counter);
  size_t blocks_before = allocator_counter_blocks(run->counter);
  allocator_counter_fail_once(run->counter, request);
  enum allocator_job_result result = run->job(run->context);
  size_t call_count = allocator_counter_calls(run->counter) - calls_before;

  int has_failed = call_count >= request;
  enum allocator_job_result expected = (has_failed != 0) ? ALLOCATOR_JOB_FAILED : ALLOCATOR_JOB_DONE;
  int is_right = result == expected && run_has_right_blocks(run, blocks_before);
  return (struct counter_round){.has_failed = has_failed, .is_right = is_right};
}

/**
 * Write a round that ended in the wrong way into a report.
 *
 * @param struct allocator_counter_report *report
 *   The report.
 * @param size_t number
 *   The number of the round.
 */
static void report_add_wrong_round(struct allocator_counter_report *report, size_t number) {
  report->wrong_count++;
  if (report->first_wrong == 0) {
    report->first_wrong = number;
  }
}

/**
 * Write a round into a report.
 *
 * @param struct allocator_counter_report *report
 *   The report.
 * @param size_t number
 *   The number of the round.
 * @param struct counter_round round
 *   What it has shown.
 */
static void report_add_round(struct allocator_counter_report *report, size_t number, struct counter_round round) {
  // Not even the first request came: the job has its memory from elsewhere.
  int is_empty = number == 1 && round.has_failed == 0;
  if (round.is_right == 0 || is_empty != 0) {
    report_add_wrong_round(report, number);
  }
  if (round.has_failed != 0) {
    report->failed_count++;
  }
}

/** {@inheritdoc} */
struct allocator_counter_report allocator_counter_fail_each(struct allocator_counter *counter, allocator_job_function job, void *context, size_t most_rounds) {
  struct allocator_counter_report report = {0, 0, 0};
  if (counter == NULL || job == NULL) {
    report.wrong_count = 1;
    return report;
  }

  size_t first_block_count = allocator_counter_blocks(counter);
  const struct counter_run run = {.counter = counter, .job = job, .context = context, .first_block_count = first_block_count};

  // The first round without a failure is the last one: the job had all its memory.
  struct counter_round round = {.has_failed = 1};
  for (size_t number = 1; round.has_failed != 0 && number <= most_rounds; number++) {
    round = run_play_round(&run, number);
    report_add_round(&report, number, round);
  }
  allocator_counter_fail_none(counter);

  // The limit came first, so the job never had all its memory.
  if (round.has_failed != 0) {
    report_add_wrong_round(&report, most_rounds + 1);
  }
  return report;
}
