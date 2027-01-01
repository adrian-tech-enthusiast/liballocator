/*
  +----------------------------------------------------------------------+
  | Copyright 2026 Adrián Morelos                                        |
  +----------------------------------------------------------------------+
  | This source file is subject to the Apache License 2.0 that is        |
  | bundled with this package in the file LICENSE, and is available      |
  | through the World Wide Web at                                        |
  | <https://www.apache.org/licenses/LICENSE-2.0>.                       |
  |                                                                      |
  | SPDX-License-Identifier: Apache-2.0                                  |
  +----------------------------------------------------------------------+
  | Author: Adrián Morelos <https://github.com/adrian-tech-enthusiast>   |
  +----------------------------------------------------------------------+
*/

/**
 * @file stress_unit_tests.c
 * @brief The tests of the stress allocator.
 */

#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <prng.h>
#include <test.h>
#include "../include/allocator_arena.h"
#include "../include/allocator_counter.h"
#include "../include/allocator_counter_failures.h"
#include "../include/allocator_counter_limits.h"
#include "../include/allocator_strict.h"
#include "../include/allocator_stress.h"
#include "chosen_allocator.h"
#include "stress_jobs.h"
#include "stress_unit_tests.h"

/**
 * The most rounds of a kind: more than any of the jobs has.
 */
#define MOST_ROUNDS 1000

/**
 * The start number of the random rounds.
 */
#define SEED 7

/**
 * How many random rounds each half has.
 */
#define RANDOM_ROUNDS 100

/**
 * The size of the arena that the wrong jobs use.
 */
#define ARENA_SIZE 200000

/**
 * A stress allocator, what is behind it, and what its job gets.
 */
struct stress_setup {

  /**
   * The array of the arena.
   *
   * @var unsigned char memory[ARENA_SIZE].
   */
  unsigned char memory[ARENA_SIZE];

  /**
   * An arena, for the jobs that write outside of their blocks.
   *
   * @var struct allocator_arena arena.
   */
  struct allocator_arena arena;

  /**
   * The counter behind the stress allocator. It sees each block that is left, and can fail.
   *
   * @var struct allocator_counter counter.
   */
  struct allocator_counter counter;

  /**
   * The stress allocator.
   *
   * @var struct allocator_stress stress.
   */
  struct allocator_stress stress;

  /**
   * What the job gets.
   *
   * @var struct job_context context.
   */
  struct job_context context;
};

/**
 * A right job, and what its rounds do. Each word of a text is one round: "." is a
 * request that is given, and "x" is one that fails.
 */
struct right_job {

  /**
   * What it does.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The job.
   *
   * @var allocator_job_function job.
   */
  allocator_job_function job;

  /**
   * The most rounds of a kind.
   *
   * @var size_t most_rounds.
   */
  size_t most_rounds;

  /**
   * The rounds before the random ones.
   *
   * @var const char *first_rounds.
   */
  const char *first_rounds;

  /**
   * The rounds after them.
   *
   * @var const char *last_rounds.
   */
  const char *last_rounds;

  /**
   * The largest number in the chances of the random rounds.
   *
   * @var size_t rarest_chance.
   */
  size_t rarest_chance;

  /**
   * True when the job stops at the first request that fails.
   *
   * @var bool is_stopping.
   */
  bool is_stopping;

  /**
   * How many requests it makes.
   *
   * @var size_t request_count.
   */
  size_t request_count;

  /**
   * The most bytes that it uses.
   *
   * @var size_t peak.
   */
  size_t peak;

  /**
   * How many rounds both halves have.
   *
   * @var size_t round_count.
   */
  size_t round_count;

  /**
   * How many rounds both halves leave out.
   *
   * @var size_t left_out_count.
   */
  size_t left_out_count;
};

/**
 * The right jobs, worked out by hand.
 */
static const struct right_job right_jobs[] = {
  {"two blocks", use_two_blocks, MOST_ROUNDS, ".. x. .x xx .x xx", ".x xx .x xx", 2, false, 2, 30, 220, 0},
  {"one block after the other", use_one_after_the_other, MOST_ROUNDS, ".. x. .x xx .x xx", ".x xx .x xx", 2, false, 2, 20, 220, 0},
  {"one block with four sizes", resize_one_block, MOST_ROUNDS, ".... x .x ..x ...x x .x ..x ...x", "...x .x x ...x .x x x", 4, true, 4, 40, 232, 0},
  {
    "ten blocks, and three rounds of a kind",
    use_ten_blocks,
    3,
    ".......... x......... ....x..... .........x xxxxxxxxxx ....xxxxxx .........x xx........ x......x.. ....x....x",
    ".........x .....xxxxx xxxxxxxxxx xxxxxxxxxx",
    16,
    false,
    10,
    80,
    228,
    64,
  },
  {"ten blocks, and one round of a kind", use_ten_blocks, 1, ".......... x......... xxxxxxxxxx xx........", ".........x xxxxxxxxxx", 16, false, 10, 80, 212, 70},
};

/**
 * A job with a problem, and what the report has to say.
 */
struct wrong_job {

  /**
   * What it does wrong.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The job.
   *
   * @var allocator_job_function job.
   */
  allocator_job_function job;

  /**
   * The problem.
   *
   * @var enum allocator_stress_problem problem.
   */
  enum allocator_stress_problem problem;

  /**
   * The first round that shows it. For a random one, only the kind is compared.
   *
   * @var struct allocator_round round.
   */
  struct allocator_round round;

  /**
   * The first request that fails there.
   *
   * @var size_t request_number.
   */
  size_t request_number;

  /**
   * The mistake with memory.
   *
   * @var enum allocator_mistake mistake.
   */
  enum allocator_mistake mistake;

  /**
   * The size of its block.
   *
   * @var size_t size.
   */
  size_t size;

  /**
   * The request that gave the block.
   *
   * @var size_t block_request.
   */
  size_t block_request;
};

/**
 * The wrong jobs.
 */
static const struct wrong_job wrong_jobs[] = {
  {"a block is lost when two requests in a row fail", lose_block_without_message, ALLOCATOR_STRESS_BLOCK_LEFT, {ALLOCATOR_ROUND_ONE_AND_ALL, 2, 0, false}, 2, ALLOCATOR_BLOCK_LEFT, 10, 1},
  {"a block is lost when exactly two requests fail", lose_block_after_two, ALLOCATOR_STRESS_BLOCK_LEFT, {ALLOCATOR_ROUND_TWO, 2, 3, false}, 2, ALLOCATOR_BLOCK_LEFT, 10, 1},
  {"three failures that only a random round has", fail_at_rare_choice, ALLOCATOR_STRESS_WRONG_RESULT, {ALLOCATOR_ROUND_RANDOM, 0, 0, false}, 1, ALLOCATOR_NO_MISTAKE, 0, 0},
  {"an old pointer is read", read_old_block, ALLOCATOR_STRESS_WRONG_RESULT, {ALLOCATOR_ROUND_NONE, 0, 0, true}, 0, ALLOCATOR_NO_MISTAKE, 0, 0},
  {"one byte too many", write_one_byte_too_many, ALLOCATOR_STRESS_MISTAKE, {ALLOCATOR_ROUND_NONE, 0, 0, true}, 0, ALLOCATOR_WRITTEN_BEHIND, 13, 2},
  {"three blocks are lost", lose_three_blocks, ALLOCATOR_STRESS_BLOCK_LEFT, {ALLOCATOR_ROUND_NONE, 0, 0, false}, 0, ALLOCATOR_BLOCK_LEFT, 10, 1},
  {"a block is lost after its new size", lose_resized_block, ALLOCATOR_STRESS_BLOCK_LEFT, {ALLOCATOR_ROUND_NONE, 0, 0, false}, 0, ALLOCATOR_BLOCK_LEFT, 30, 2},
  {"a block is freed twice", free_block_twice, ALLOCATOR_STRESS_MISTAKE, {ALLOCATOR_ROUND_NONE, 0, 0, false}, 0, ALLOCATOR_UNKNOWN_BLOCK, 0, 0},
  {"a failure is hidden", hide_failure, ALLOCATOR_STRESS_WRONG_RESULT, {ALLOCATOR_ROUND_ONE, 2, 0, false}, 2, ALLOCATOR_NO_MISTAKE, 0, 0},
  {"a failure without a reason", fail_without_reason, ALLOCATOR_STRESS_NO_REASON, {ALLOCATOR_ROUND_NONE, 0, 0, false}, 0, ALLOCATOR_NO_MISTAKE, 0, 0},
  {"a result that there isn't", give_unknown_result, ALLOCATOR_STRESS_WRONG_RESULT, {ALLOCATOR_ROUND_NONE, 0, 0, false}, 0, ALLOCATOR_NO_MISTAKE, 0, 0},
};

/**
 * When a job changes, and the round that shows it.
 */
struct change {

  /**
   * What happens.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * In how many runs the job asks for three blocks.
   *
   * @var size_t full_run_count.
   */
  size_t full_run_count;

  /**
   * For how many it asks after that.
   *
   * @var size_t later_block_count.
   */
  size_t later_block_count;

  /**
   * What fails in the round.
   *
   * @var enum allocator_round_kind kind.
   */
  enum allocator_round_kind kind;

  /**
   * The first number of its kind.
   *
   * @var size_t first.
   */
  size_t first;

  /**
   * The second one.
   *
   * @var size_t second.
   */
  size_t second;
};

/**
 * The changes. The rounds are: 1 without a failure, 3 with one request that fails, 3
 * with all after it too, the pairs 1 and 2, 1 and 3, 2 and 3, 100 random ones, and the
 * limit of 29 bytes for three blocks of 10.
 */
static const struct change changes[] = {
  {"the only request to fail doesn't come", 1, 2, ALLOCATOR_ROUND_ONE, 3, 0},
  {"the first of all to fail doesn't come", 6, 2, ALLOCATOR_ROUND_ONE_AND_ALL, 3, 0},
  {"the second of two to fail doesn't come", 8, 2, ALLOCATOR_ROUND_TWO, 1, 3},
  {"both of two to fail don't come", 9, 1, ALLOCATOR_ROUND_TWO, 2, 3},
  {"no request reaches the limit", 110, 2, ALLOCATOR_ROUND_TOTAL, 29, 0},
};

/**
 * Get a job ready to run.
 *
 * @param struct job_context *context
 *   What the job gets.
 * @param struct allocator_stress *stress
 *   The stress allocator.
 */
static void prepare_job(struct job_context *context, struct allocator_stress *stress) {
  memset(context, 0, sizeof(*context));
  context->functions = allocator_stress_functions(stress);
  context->wanted_size = 100;
}

/**
 * Start a stress allocator, and get its job ready.
 *
 * @param struct stress_setup *setup
 *   Gets the counter, the stress allocator and what the job gets.
 * @param const struct allocator *source
 *   Where the blocks of the counter come from.
 *
 * @return bool
 *   True when it started.
 */
static bool start_setup(struct stress_setup *setup, const struct allocator *source) {
  bool is_started = (allocator_counter_start(&setup->counter, source) == ALLOCATOR_OK);
  struct allocator counting = allocator_counter_functions(&setup->counter);

  // A local variable holds anything before its start.
  memset(&setup->stress, 0x5A, sizeof(setup->stress));
  is_started = is_started && allocator_stress_start(&setup->stress, &counting) == ALLOCATOR_OK;
  prepare_job(&setup->context, &setup->stress);
  return is_started;
}

/**
 * Start a stress allocator on malloc().
 *
 * @param struct stress_setup *setup
 *   Gets the stress allocator.
 *
 * @return bool
 *   True when it started.
 */
static bool start_plain_setup(struct stress_setup *setup) {
  const struct allocator *plain = plain_allocator();
  return start_setup(setup, plain);
}

/**
 * Start a stress allocator on malloc(), and ask it for a block before its first run.
 *
 * @param struct stress_setup *setup
 *   Gets the stress allocator.
 * @param size_t size
 *   The size of the block in bytes.
 *
 * @return void*
 *   The block. NULL when there is none, or when something didn't start.
 */
static void* start_with_block(struct stress_setup *setup, size_t size) {
  bool is_started = start_plain_setup(setup);
  if (!is_started) {
    return NULL;
  }
  const struct allocator *functions = &setup->context.functions;
  return functions->allocate(size, functions->context);
}

/**
 * Start a stress allocator on an arena, where a write outside of a block does no harm.
 *
 * @param struct stress_setup *setup
 *   Gets the stress allocator.
 *
 * @return bool
 *   True when it started.
 */
static bool start_arena_setup(struct stress_setup *setup) {
  memset(setup->memory, 0, sizeof(setup->memory));
  enum allocator_status status = allocator_arena_start(&setup->arena, setup->memory, sizeof(setup->memory));
  struct allocator pieces = allocator_arena_functions(&setup->arena);
  return status == ALLOCATOR_OK && start_setup(setup, &pieces);
}

/**
 * Put rounds behind a text, with a space between them.
 *
 * @param char *text
 *   The text, which has room for LOG_SIZE characters.
 * @param const char *rounds
 *   The rounds. When there are none, nothing changes.
 */
static void add_rounds(char *text, const char *rounds) {
  size_t length = strlen(text);
  size_t added_length = strlen(rounds);
  if (added_length == 0 || length + added_length + 2 > LOG_SIZE) {
    return;
  }
  if (length > 0) {
    text[length] = ' ';
    length++;
  }
  memcpy(&text[length], rounds, added_length + 1);
}

/**
 * Work out one random round of a job without the library.
 *
 * @param char *word_out
 *   Receives its letters, without a zero byte at the end.
 * @param const struct right_job *job
 *   The job.
 * @param size_t seed
 *   The start number of the round.
 * @param size_t chance
 *   One request of this many fails.
 *
 * @return size_t
 *   The number of letters.
 */
static size_t write_random_round(char *word_out, const struct right_job *job, size_t seed, size_t chance) {
  size_t length = 0;
  bool is_over = false;
  while (length < job->request_count && !is_over) {
    uint64_t number = prng_child_seed(seed, length);
    bool is_failed = (number % chance == 0);
    word_out[length] = is_failed ? 'x' : '.';
    is_over = is_failed && job->is_stopping;
    length++;
  }
  return length;
}

/**
 * Put the random rounds of a job behind a text. Their chances are 1 in 2, 1 in 4 and so on,
 * and start again after the rarest one.
 *
 * @param char *text
 *   The text, which has room for LOG_SIZE characters.
 * @param const struct right_job *job
 *   The job.
 */
static void add_random_rounds(char *text, const struct right_job *job) {
  size_t length = strlen(text);
  size_t chance = 2;
  for (size_t i = 0; i < RANDOM_ROUNDS; i++) {
    text[length] = ' ';
    length++;
    length += write_random_round(&text[length], job, SEED + i, chance);
    chance = (chance < job->rarest_chance) ? 2 * chance : 2;
  }
  text[length] = '\0';
}

/**
 * Write the rounds of a whole run: the two halves are the same.
 *
 * @param char text_out[LOG_SIZE]
 *   Receives the text.
 * @param const struct right_job *job
 *   The job.
 */
static void write_expected_log(char text_out[LOG_SIZE], const struct right_job *job) {
  text_out[0] = '\0';
  for (int half = 0; half < 2; half++) {
    add_rounds(text_out, job->first_rounds);
    add_random_rounds(text_out, job);
    add_rounds(text_out, job->last_rounds);
  }
}

/**
 * Compare the report about a right job with the numbers by hand.
 *
 * @param const struct allocator_stress_report *report
 *   The report.
 * @param const struct right_job *job
 *   The job.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t check_right_report(const struct allocator_stress_report *report, const struct right_job *job) {
  bool has_no_problem = report->problem == ALLOCATOR_STRESS_NO_PROBLEM && report->problem_count == 0;
  bool is_measured = report->request_count == job->request_count && report->peak == job->peak;
  bool is_counted = report->round_count == job->round_count && report->left_out_count == job->left_out_count;
  size_t failure_count = unit_test_report("a right job has no problem", job->name, has_no_problem && report->done_count == 0);
  failure_count += unit_test_report("the requests and the peak", job->name, is_measured);
  failure_count += unit_test_report("the number of rounds", job->name, is_counted);
  return failure_count;
}

/**
 * Ask for a block of 100 bytes after a run, from a source that gives no larger one. So
 * nothing fails any more, and the block has no guards.
 *
 * @param struct stress_setup *setup
 *   The stress allocator after its run.
 * @param const char *name
 *   The job of the run.
 *
 * @return size_t
 *   0 when the test passed; otherwise 1.
 */
static size_t check_later_block(struct stress_setup *setup, const char *name) {
  const struct allocator *functions = &setup->context.functions;
  enum allocator_status limit_status = allocator_counter_limit_block(&setup->counter, 100);
  void *block = functions->allocate(100, functions->context);
  if (block != NULL) {
    functions->release(block, functions->context);
  }
  return unit_test_report("the next block comes from the source", name, limit_status == ALLOCATOR_OK && block != NULL);
}

/**
 * Run a right job, and compare each of its rounds with those by hand. A block from
 * before the run is in use all the time.
 *
 * @param const struct right_job *job
 *   The job.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_right_job(const struct right_job *job) {
  static struct stress_setup setup;
  static char expected_log[LOG_SIZE];
  void *earlier_block = start_with_block(&setup, 5000);
  if (earlier_block == NULL) {
    return unit_test_report("a right job starts", job->name, false);
  }
  allocator_stress_set_seed(&setup.stress, SEED);
  struct allocator_stress_report report = allocator_stress_run(&setup.stress, job->most_rounds, job->job, &setup.context);
  size_t failure_count = check_right_report(&report, job);
  write_expected_log(expected_log, job);
  int difference = strcmp(setup.context.log, expected_log);
  failure_count += unit_test_report("each round is as worked out by hand", job->name, difference == 0 && setup.context.run_count == job->round_count);
  failure_count += check_later_block(&setup, job->name);
  setup.context.functions.release(earlier_block, setup.context.functions.context);
  size_t left_count = allocator_counter_blocks(&setup.counter);
  failure_count += unit_test_report("the source has every block back", job->name, left_count == 0);
  return failure_count;
}

/**
 * Tell whether a report names the right round.
 *
 * @param const struct allocator_round *round
 *   The round of the report.
 * @param const struct allocator_round *expected
 *   The right one. For a random round, only the kind is compared.
 *
 * @return bool
 *   True when it does.
 */
static bool is_right_round(const struct allocator_round *round, const struct allocator_round *expected) {
  if (round->kind != expected->kind || round->is_strict != expected->is_strict) {
    return false;
  }
  if (expected->kind == ALLOCATOR_ROUND_RANDOM) {
    return true;
  }
  return round->first == expected->first && round->second == expected->second;
}

/**
 * Compare a report with what it has to say about a wrong job.
 *
 * @param const struct allocator_stress_report *report
 *   The report.
 * @param const struct wrong_job *job
 *   The job.
 *
 * @return bool
 *   True when it is right.
 */
static bool is_right_report(const struct allocator_stress_report *report, const struct wrong_job *job) {
  if (!is_right_round(&report->round, &job->round)) {
    return false;
  }
  if (report->problem != job->problem || report->request_number != job->request_number) {
    return false;
  }
  const struct allocator_finding *finding = &report->finding;
  return finding->mistake == job->mistake && finding->size == job->size && finding->request_number == job->block_request;
}

/**
 * Run a wrong job, and then the round of its report alone.
 *
 * @param const struct wrong_job *job
 *   The job.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_wrong_job(const struct wrong_job *job) {
  static struct stress_setup setup;
  bool is_started = start_arena_setup(&setup);
  if (!is_started) {
    return unit_test_report("a wrong job starts", job->name, false);
  }
  allocator_stress_set_seed(&setup.stress, SEED);
  struct allocator_stress_report report = allocator_stress_run(&setup.stress, MOST_ROUNDS, job->job, &setup.context);
  bool is_right = is_right_report(&report, job);
  size_t failure_count = unit_test_report("the report names the problem", job->name, is_right);
  failure_count += unit_test_report("the rounds with a problem are counted", job->name, report.problem_count >= 1);
  report = allocator_stress_repeat(&setup.stress, &report.round, job->job, &setup.context);
  is_right = is_right_report(&report, job);
  failure_count += unit_test_report("its round alone shows it again", job->name, is_right);
  failure_count += unit_test_report("one round alone counts as one", job->name, report.problem_count == 1 && report.round_count == 1);
  return failure_count;
}

/**
 * Count the rounds of a log in which only the first of two requests failed.
 *
 * @param const char *log
 *   The log.
 *
 * @return size_t
 *   Their number.
 */
static size_t count_second_ways(const char *log) {
  size_t count = 0;
  const char *word = strstr(log, "x.");
  while (word != NULL) {
    count++;
    word = strstr(word + 1, "x.");
  }
  return count;
}

/**
 * Run a job that does with less memory when a request fails.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_second_way(void) {
  static struct stress_setup setup;
  bool is_started = start_plain_setup(&setup);
  if (!is_started) {
    return unit_test_report("a job with a second way", "it starts", false);
  }
  allocator_stress_set_seed(&setup.stress, SEED);
  struct allocator_stress_report report = allocator_stress_run(&setup.stress, MOST_ROUNDS, use_second_way, &setup.context);
  size_t done_count = count_second_ways(setup.context.log);
  size_t failure_count = unit_test_report("a job with a second way", "it is no problem", report.problem == ALLOCATOR_STRESS_NO_PROBLEM && report.round_count == 212);
  failure_count += unit_test_report("a job with a second way", "the report counts how often it was used", report.done_count == done_count && done_count > 6);
  const struct allocator_round one_failure = {ALLOCATOR_ROUND_ONE, 1, 0, false};
  report = allocator_stress_repeat(&setup.stress, &one_failure, use_second_way, &setup.context);
  failure_count += unit_test_report("a job with a second way", "one round alone counts it too", report.done_count == 1 && report.request_count == 2 && report.peak == 10);
  return failure_count;
}

/**
 * Run a job that asks for less from a certain run on.
 *
 * @param const struct change *change
 *   When it changes, and the round that shows it.
 *
 * @return size_t
 *   0 when the test passed; otherwise 1.
 */
static size_t test_less_later(const struct change *change) {
  static struct stress_setup setup;
  bool is_started = start_plain_setup(&setup);
  if (!is_started) {
    return unit_test_report("a job that asks for less later", "it starts", false);
  }
  allocator_stress_set_seed(&setup.stress, SEED);
  setup.context.full_run_count = change->full_run_count;
  setup.context.later_block_count = change->later_block_count;
  struct allocator_stress_report report = allocator_stress_run(&setup.stress, MOST_ROUNDS, ask_less_later, &setup.context);
  const struct allocator_round expected = {change->kind, change->first, change->second, false};
  bool is_right = is_right_round(&report.round, &expected);
  return unit_test_report("a job that asks for less later", change->name, report.problem == ALLOCATOR_STRESS_NOT_THE_SAME && is_right);
}

/**
 * Repeat one round alone, in which the request that has to fail never comes. Nobody knows
 * then what the job did before.
 *
 * @return size_t
 *   0 when the test passed; otherwise 1.
 */
static size_t test_less_in_one_round(void) {
  static struct stress_setup setup;
  bool is_started = start_plain_setup(&setup);
  setup.context.later_block_count = 2;
  const struct allocator_round third_request = {ALLOCATOR_ROUND_ONE, 3, 0, false};
  struct allocator_stress_report report = allocator_stress_repeat(&setup.stress, &third_request, ask_less_later, &setup.context);
  bool is_right = report.problem == ALLOCATOR_STRESS_NO_PROBLEM && report.request_number == 0;
  return unit_test_report("a job that asks for less later", "one round alone is no problem", is_started && is_right);
}

/**
 * Run a job that asks for more from its 100th run on.
 *
 * @return size_t
 *   0 when the test passed; otherwise 1.
 */
static size_t test_more_later(void) {
  static struct stress_setup setup;
  bool is_started = start_plain_setup(&setup);
  allocator_stress_set_seed(&setup.stress, SEED);
  struct allocator_stress_report report = allocator_stress_run(&setup.stress, MOST_ROUNDS, ask_more_later, &setup.context);
  bool is_right = report.problem == ALLOCATOR_STRESS_NOT_THE_SAME && report.round.kind == ALLOCATOR_ROUND_NONE && report.round.is_strict;
  return unit_test_report("a job that asks for more later", "the other peak is told", is_started && is_right);
}

/**
 * Run jobs that don't do the same each time.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_not_the_same(void) {
  size_t failure_count = test_less_in_one_round();
  failure_count += test_more_later();
  for (size_t i = 0; i < sizeof(changes) / sizeof(changes[0]); i++) {
    failure_count += test_less_later(&changes[i]);
  }
  return failure_count;
}

/**
 * Use a source that never gives a block of more than 5,000 bytes.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_small_source(void) {
  static struct stress_setup setup;
  bool is_started = start_plain_setup(&setup);
  is_started = is_started && allocator_counter_limit_block(&setup.counter, 5000) == ALLOCATOR_OK;
  if (!is_started) {
    return unit_test_report("a request that the source never grants", "the job starts", false);
  }
  allocator_stress_set_seed(&setup.stress, SEED);
  setup.context.wanted_size = 5001;
  struct allocator_stress_report report = allocator_stress_run(&setup.stress, MOST_ROUNDS, use_second_way, &setup.context);
  bool is_right = report.problem == ALLOCATOR_STRESS_NO_PROBLEM && report.request_count == 2 && report.round_count == 218;
  size_t failure_count = unit_test_report("a request that the source never grants", "the job takes its second way in each round", is_right);
  size_t done_count = count_second_ways(setup.context.log);
  failure_count += unit_test_report("a request that the source never grants", "the report counts each round that did its work, the first one too", report.done_count == done_count);

  prepare_job(&setup.context, &setup.stress);
  setup.context.wanted_size = 5000;
  report = allocator_stress_run(&setup.stress, MOST_ROUNDS, use_second_way, &setup.context);
  is_right = report.problem == ALLOCATOR_STRESS_NOT_RUN && report.round.is_strict && report.request_number == 1;
  failure_count += unit_test_report("a request that the source never grants", "there is no room for the guards of the strict allocator", is_right);
  return failure_count;
}

/**
 * What many runs gave, each one with another request of the source that failed.
 */
struct failing_runs {

  /**
   * How many of them said that they couldn't go on.
   *
   * @var size_t refused_count.
   */
  size_t refused_count;

  /**
   * How many named another problem, or left a block.
   *
   * @var size_t wrong_count.
   */
  size_t wrong_count;

  /**
   * The rounds that these runs have played before they said so.
   *
   * @var size_t refused_round_count.
   */
  size_t refused_round_count;
};

/**
 * Run a right job while one request of the stress allocator to its source fails.
 *
 * @param struct stress_setup *setup
 *   The stress allocator.
 * @param size_t call_number
 *   Which request it is.
 * @param struct failing_runs *runs
 *   Gets what the run gave.
 */
static void add_failing_run(struct stress_setup *setup, size_t call_number, struct failing_runs *runs) {
  prepare_job(&setup->context, &setup->stress);
  allocator_counter_fail_once(&setup->counter, call_number);
  struct allocator_stress_report report = allocator_stress_run(&setup->stress, MOST_ROUNDS, use_two_blocks, &setup->context);
  allocator_counter_fail_none(&setup->counter);
  size_t left_count = allocator_counter_blocks(&setup->counter);
  bool is_refused = (report.problem == ALLOCATOR_STRESS_NOT_RUN);
  bool is_right = is_refused || report.problem == ALLOCATOR_STRESS_NO_PROBLEM;
  if (is_refused) {
    runs->refused_count++;
    runs->refused_round_count += report.round_count;
  }
  runs->wrong_count += (is_right && left_count == 0) ? 0 : 1;
}

/**
 * Make each request of the stress allocator to its own source fail, one after the
 * other.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_failing_source(void) {
  static struct stress_setup setup;
  bool is_started = start_plain_setup(&setup);
  if (!is_started) {
    return unit_test_report("a source without memory", "the job starts", false);
  }
  allocator_stress_set_seed(&setup.stress, SEED);
  struct failing_runs runs = {.refused_count = 0, .wrong_count = 0, .refused_round_count = 0};
  for (size_t i = 1; i <= 1000; i++) {
    add_failing_run(&setup, i, &runs);
  }
  size_t failure_count = unit_test_report("a source without memory", "a right job has no other problem, and nothing is left", runs.wrong_count == 0);
  failure_count += unit_test_report("a source without memory", "the runs that can't go on say so", runs.refused_count == 10);

  // The lists of a run find no memory in five requests of the first round, in one of the
  // second round, and in four of the 111th: the first one with the strict allocator.
  failure_count += unit_test_report("a source without memory", "they stop in the round where it is missing", runs.refused_round_count == 5 + 2 + 4 * 111);
  return failure_count;
}

/**
 * Check that a report says twice that nothing ran: in its problem, and in its count.
 *
 * @param const struct allocator_stress_report *report
 *   The report.
 * @param const char *function
 *   The function that gave it.
 * @param const char *name
 *   What was wrong.
 *
 * @return size_t
 *   0 when it does; otherwise 1.
 */
static size_t check_not_run(const struct allocator_stress_report *report, const char *function, const char *name) {
  bool is_told = report->problem == ALLOCATOR_STRESS_NOT_RUN && report->problem_count == 1;
  return unit_test_report(function, name, is_told);
}

/**
 * A run that is refused.
 */
struct refused_run {

  /**
   * What is wrong.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * True when there is a stress allocator.
   *
   * @var bool has_stress.
   */
  bool has_stress;

  /**
   * The job, or NULL.
   *
   * @var allocator_job_function job.
   */
  allocator_job_function job;

  /**
   * The most rounds of a kind.
   *
   * @var size_t most_rounds.
   */
  size_t most_rounds;
};

/**
 * The runs that are refused.
 */
static const struct refused_run refused_runs[] = {
  {"no stress allocator", false, use_two_blocks, MOST_ROUNDS},
  {"no job", true, NULL, MOST_ROUNDS},
  {"no round", true, use_two_blocks, 0},
  {"a job that asks for nothing", true, use_no_memory, MOST_ROUNDS},
};

/**
 * A round that can't be played.
 */
struct wrong_round {

  /**
   * What is wrong.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The round.
   *
   * @var struct allocator_round round.
   */
  struct allocator_round round;
};

/**
 * The rounds that can't be played.
 */
static const struct wrong_round wrong_rounds[] = {
  {"a kind that doesn't exist", {(enum allocator_round_kind)7, 1, 2, false}},
  {"the request 0", {ALLOCATOR_ROUND_ONE, 0, 0, false}},
  {"the request 0, and all after it", {ALLOCATOR_ROUND_ONE_AND_ALL, 0, 0, false}},
  {"the requests 0 and 1", {ALLOCATOR_ROUND_TWO, 0, 1, false}},
  {"the requests 1 and 0", {ALLOCATOR_ROUND_TWO, 1, 0, false}},
  {"the same request twice", {ALLOCATOR_ROUND_TWO, 1, 1, false}},
  {"a chance of 1 in 0", {ALLOCATOR_ROUND_RANDOM, 1, 0, false}},
};

/**
 * Repeat each round that can't be played.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_wrong_rounds(void) {
  static struct stress_setup setup;
  bool is_started = start_plain_setup(&setup);
  size_t failure_count = unit_test_report("allocator_stress_start()", "for the rounds that can't be played", is_started);
  for (size_t i = 0; i < sizeof(wrong_rounds) / sizeof(wrong_rounds[0]); i++) {
    struct allocator_stress_report report = allocator_stress_repeat(&setup.stress, &wrong_rounds[i].round, use_two_blocks, &setup.context);
    failure_count += check_not_run(&report, "allocator_stress_repeat()", wrong_rounds[i].name);
  }
  failure_count += unit_test_report("allocator_stress_repeat()", "the job never runs then", setup.context.run_count == 0);
  return failure_count;
}

/**
 * Run the job with ten blocks, and keep its rounds.
 *
 * @param struct stress_setup *setup
 *   The stress allocator, whose start number is set.
 * @param char log_out[LOG_SIZE]
 *   Receives the rounds.
 *
 * @return int
 *   0 when the job had no problem; otherwise 1.
 */
static int log_ten_blocks(struct stress_setup *setup, char log_out[LOG_SIZE]) {
  prepare_job(&setup->context, &setup->stress);
  struct allocator_stress_report report = allocator_stress_run(&setup->stress, MOST_ROUNDS, use_ten_blocks, &setup->context);
  memcpy(log_out, setup->context.log, LOG_SIZE);
  return (report.problem == ALLOCATOR_STRESS_NO_PROBLEM) ? 0 : 1;
}

/**
 * Run a job with the start number of the library, with the same one set, and with
 * another one.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_seed(void) {
  static struct stress_setup setup;
  static char first_log[LOG_SIZE];
  static char same_log[LOG_SIZE];
  static char other_log[LOG_SIZE];
  bool is_started = start_plain_setup(&setup);
  int problem_count = log_ten_blocks(&setup, first_log);
  allocator_stress_set_seed(&setup.stress, 1);
  problem_count += log_ten_blocks(&setup, same_log);
  allocator_stress_set_seed(&setup.stress, 1000);
  problem_count += log_ten_blocks(&setup, other_log);
  int same_difference = strcmp(same_log, first_log);
  int other_difference = strcmp(other_log, first_log);
  size_t failure_count = unit_test_report("allocator_stress_set_seed()", "the job has no problem with any start number", is_started && problem_count == 0);
  failure_count += unit_test_report("allocator_stress_set_seed()", "without it, the random rounds start from 1", same_difference == 0);
  failure_count += unit_test_report("allocator_stress_set_seed()", "another number gives other rounds", other_difference != 0);
  return failure_count;
}

/**
 * Start a stress allocator, and then again with sources that are refused, and with a right one.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_start(void) {
  struct allocator_stress stress;
  const struct allocator *plain = plain_allocator();
  struct allocator without_release = *plain;
  without_release.release = NULL;
  enum allocator_status first_status = allocator_stress_start(&stress, plain);
  struct allocator own_functions = allocator_stress_functions(&stress);
  enum allocator_status no_stress_status = allocator_stress_start(NULL, plain);
  enum allocator_status source_status = allocator_stress_start(&stress, &without_release);
  enum allocator_status own_status = allocator_stress_start(&stress, &own_functions);
  enum allocator_status right_status = allocator_stress_start(&stress, plain);
  size_t failure_count = unit_test_report("allocator_stress_start()", "no stress allocator is refused", no_stress_status == ALLOCATOR_BAD_ARGUMENT);
  failure_count += unit_test_report("allocator_stress_start()", "a source that can't free is refused", source_status == ALLOCATOR_BAD_ARGUMENT);
  failure_count += unit_test_report("allocator_stress_start()", "the stress allocator itself is refused as its source", first_status == ALLOCATOR_OK && own_status == ALLOCATOR_BAD_ARGUMENT);
  failure_count += unit_test_report("allocator_stress_start()", "it starts after three refusals", right_status == ALLOCATOR_OK);
  return failure_count;
}

/**
 * Make each run that is refused.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_refused_runs(void) {
  static struct stress_setup setup;
  bool is_started = start_plain_setup(&setup);
  size_t failure_count = unit_test_report("allocator_stress_start()", "for the runs that are refused", is_started);
  for (size_t i = 0; i < sizeof(refused_runs) / sizeof(refused_runs[0]); i++) {
    struct allocator_stress *stress = (refused_runs[i].has_stress) ? &setup.stress : NULL;
    struct allocator_stress_report report = allocator_stress_run(stress, refused_runs[i].most_rounds, refused_runs[i].job, &setup.context);
    failure_count += check_not_run(&report, "allocator_stress_run()", refused_runs[i].name);
  }
  failure_count += unit_test_report("allocator_stress_run()", "the job never ran", setup.context.run_count == 0);
  return failure_count;
}

/**
 * Repeat a right round without what it needs.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_refused_repeats(void) {
  static struct stress_setup setup;
  bool is_started = start_plain_setup(&setup);
  const struct allocator_round usual = {ALLOCATOR_ROUND_NONE, 0, 0, false};
  struct allocator_stress_report no_stress = allocator_stress_repeat(NULL, &usual, use_two_blocks, &setup.context);
  struct allocator_stress_report no_job = allocator_stress_repeat(&setup.stress, &usual, NULL, &setup.context);
  struct allocator_stress_report no_round = allocator_stress_repeat(&setup.stress, NULL, use_two_blocks, &setup.context);
  struct allocator_stress_report no_request = allocator_stress_repeat(&setup.stress, &usual, use_no_memory, &setup.context);
  size_t failure_count = check_not_run(&no_stress, "allocator_stress_repeat()", "no stress allocator");
  failure_count += check_not_run(&no_job, "allocator_stress_repeat()", "no job");
  failure_count += check_not_run(&no_round, "allocator_stress_repeat()", "no round");
  failure_count += check_not_run(&no_request, "allocator_stress_repeat()", "a job that asks for nothing");
  failure_count += unit_test_report("allocator_stress_repeat()", "the job never ran", is_started && setup.context.run_count == 0);
  return failure_count;
}

/**
 * Rounds that are played alone, one after the other, and what their reports have to say
 * about the block.
 */
static const struct wrong_job strict_rounds[] = {
  {"a request that failed before the mistake counts too", write_one_byte_too_many, ALLOCATOR_STRESS_MISTAKE, {ALLOCATOR_ROUND_ONE, 1, 0, true}, 1, ALLOCATOR_WRITTEN_BEHIND, 13, 2},
  {"a block that is freed twice is still known", free_block_twice, ALLOCATOR_STRESS_MISTAKE, {ALLOCATOR_ROUND_NONE, 0, 0, true}, 0, ALLOCATOR_USED_AFTER_FREE, 40, 1},
  {"a damaged block that is left: the damage goes first", lose_damaged_block, ALLOCATOR_STRESS_MISTAKE, {ALLOCATOR_ROUND_NONE, 0, 0, true}, 0, ALLOCATOR_WRITTEN_BEHIND, 13, 1},
  {"a later round isn't blamed for it", use_two_blocks, ALLOCATOR_STRESS_NO_PROBLEM, {ALLOCATOR_ROUND_NONE, 0, 0, true}, 0, ALLOCATOR_NO_MISTAKE, 0, 0},
};

/**
 * Play these rounds.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_strict_rounds(void) {
  static struct stress_setup setup;
  bool is_started = start_arena_setup(&setup);
  size_t failure_count = unit_test_report("allocator_stress_start()", "for rounds with the strict allocator", is_started);
  for (size_t i = 0; i < sizeof(strict_rounds) / sizeof(strict_rounds[0]); i++) {
    struct allocator_stress_report report = allocator_stress_repeat(&setup.stress, &strict_rounds[i].round, strict_rounds[i].job, &setup.context);
    bool is_right = is_right_report(&report, &strict_rounds[i]);
    failure_count += unit_test_report("a round with the strict allocator", strict_rounds[i].name, is_right);
  }
  return failure_count;
}

/**
 * A round with a limit, for the job that asks for 10 bytes and for 20.
 */
struct limit_round {

  /**
   * What it shows.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The round.
   *
   * @var struct allocator_round round.
   */
  struct allocator_round round;

  /**
   * The request that has to fail; 0 for none.
   *
   * @var size_t request_number.
   */
  size_t request_number;
};

/**
 * The rounds at both sides of the limits.
 */
static const struct limit_round limit_rounds[] = {
  {"all blocks together may reach it", {ALLOCATOR_ROUND_TOTAL, 30, 0, false}, 0},
  {"all blocks together may not pass it", {ALLOCATOR_ROUND_TOTAL, 29, 0, false}, 2},
  {"a block may reach it", {ALLOCATOR_ROUND_BLOCK, 20, 0, false}, 0},
  {"a block may not pass it", {ALLOCATOR_ROUND_BLOCK, 19, 0, false}, 2},
};

/**
 * Play rounds with a limit that the job reaches to the byte.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_exact_limits(void) {
  static struct stress_setup setup;
  bool is_started = start_plain_setup(&setup);
  size_t failure_count = unit_test_report("allocator_stress_start()", "for rounds with a limit", is_started);
  for (size_t i = 0; i < sizeof(limit_rounds) / sizeof(limit_rounds[0]); i++) {
    struct allocator_stress_report report = allocator_stress_repeat(&setup.stress, &limit_rounds[i].round, use_two_blocks, &setup.context);
    bool is_right = report.problem == ALLOCATOR_STRESS_NO_PROBLEM && report.request_number == limit_rounds[i].request_number;
    failure_count += unit_test_report("a limit", limit_rounds[i].name, is_right);
  }
  return failure_count;
}

/**
 * Let a job change a block that was there before the run.
 *
 * @return size_t
 *   0 when the test passed; otherwise 1.
 */
static size_t test_earlier_block(void) {
  static struct stress_setup setup;
  struct job_context *context = &setup.context;
  void *earlier_block = start_with_block(&setup, 50);
  context->earlier_block = earlier_block;
  if (earlier_block == NULL) {
    return unit_test_report("a block from before the run", "it is there", false);
  }
  const struct allocator_round usual = {ALLOCATOR_ROUND_NONE, 0, 0, false};
  struct allocator_stress_report report = allocator_stress_repeat(&setup.stress, &usual, resize_earlier_block, context);
  bool is_right = report.problem == ALLOCATOR_STRESS_NO_PROBLEM && report.request_count == 1 && report.peak == 50;
  context->functions.release(context->earlier_block, context->functions.context);
  return unit_test_report("a block from before the run", "the job doesn't have to free it, and only its new bytes count", is_right);
}

/**
 * Hand a stress allocator an address outside of a run that it never gave.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_unknown_block(void) {
  struct allocator_strict strict;
  struct allocator_stress stress;
  const struct allocator *plain = plain_allocator();
  bool is_started = (allocator_strict_start(&strict, 0, plain) == ALLOCATOR_OK);
  struct allocator strict_functions = allocator_strict_functions(&strict);
  is_started = is_started && allocator_stress_start(&stress, &strict_functions) == ALLOCATOR_OK;
  if (!is_started) {
    return unit_test_report("an address that is no block", "both of them start", false);
  }
  struct allocator functions = allocator_stress_functions(&stress);
  int number = 0;
  const void *resized = functions.resize(&number, 100, functions.context);
  functions.release(&number, functions.context);
  size_t mistake_count = allocator_strict_finish(&strict);
  return unit_test_report("an address that is no block", "outside of a run, the source gets it", resized == NULL && mistake_count == 2);
}

/**
 * Run every right job and every wrong one.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_jobs(void) {
  size_t failure_count = 0;
  for (size_t i = 0; i < sizeof(right_jobs) / sizeof(right_jobs[0]); i++) {
    failure_count += test_right_job(&right_jobs[i]);
  }
  for (size_t i = 0; i < sizeof(wrong_jobs) / sizeof(wrong_jobs[0]); i++) {
    failure_count += test_wrong_job(&wrong_jobs[i]);
  }
  return failure_count;
}

/**
 * Start a stress allocator as the other tests of this group do.
 *
 * @return size_t
 *   0 when it starts; otherwise 1, and none of them can run.
 */
static size_t test_right_start(void) {
  struct allocator_stress stress;
  const struct allocator *plain = plain_allocator();
  enum allocator_status status = allocator_stress_start(&stress, plain);
  return unit_test_report("allocator_stress_start()", "a right start", status == ALLOCATOR_OK);
}

/** {@inheritdoc} */
size_t run_stress_unit_tests(void) {
  size_t start_failures = test_right_start();
  if (start_failures > 0) {
    return start_failures;
  }
  size_t failure_count = test_jobs();
  failure_count += test_second_way();
  failure_count += test_not_the_same();
  failure_count += test_small_source();
  failure_count += test_failing_source();
  failure_count += test_start();
  failure_count += test_refused_runs();
  failure_count += test_refused_repeats();
  failure_count += test_wrong_rounds();
  failure_count += test_seed();
  failure_count += test_strict_rounds();
  failure_count += test_exact_limits();
  failure_count += test_earlier_block();
  failure_count += test_unknown_block();
  return failure_count;
}
