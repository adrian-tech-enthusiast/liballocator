#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <prng.h>
#include <test.h>
#include "../include/allocator_arena.h"
#include "../include/allocator_counter.h"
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
   * @var allocator_job job.
   */
  allocator_job job;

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
   * 1 when the job stops at the first request that fails; otherwise 0.
   *
   * @var int is_stopping.
   */
  int is_stopping;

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
  {"two blocks", use_two_blocks, MOST_ROUNDS, ".. x. .x xx .x xx", ".x xx .x xx", 2, 0, 2, 30, 220, 0},
  {"one block after the other", use_one_after_the_other, MOST_ROUNDS, ".. x. .x xx .x xx", ".x xx .x xx", 2, 0, 2, 20, 220, 0},
  {"one block with four sizes", resize_one_block, MOST_ROUNDS, ".... x .x ..x ...x x .x ..x ...x", "...x .x x ...x .x x x", 4, 1, 4, 40, 232, 0},
  {
    "ten blocks, and three rounds of a kind",
    use_ten_blocks,
    3,
    ".......... x......... ....x..... .........x xxxxxxxxxx ....xxxxxx .........x xx........ x......x.. ....x....x",
    ".........x .....xxxxx xxxxxxxxxx xxxxxxxxxx",
    16,
    0,
    10,
    80,
    228,
    64,
  },
  {"ten blocks, and one round of a kind", use_ten_blocks, 1, ".......... x......... xxxxxxxxxx xx........", ".........x xxxxxxxxxx", 16, 0, 10, 80, 212, 70},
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
   * @var allocator_job job.
   */
  allocator_job job;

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
  {"a block is lost when two requests in a row fail", lose_block_without_message, ALLOCATOR_STRESS_BLOCK_LEFT, {ALLOCATOR_ROUND_ONE_AND_ALL, 2, 0, 0}, 2, ALLOCATOR_BLOCK_LEFT, 10, 1},
  {"a block is lost when exactly two requests fail", lose_block_after_two, ALLOCATOR_STRESS_BLOCK_LEFT, {ALLOCATOR_ROUND_TWO, 2, 3, 0}, 2, ALLOCATOR_BLOCK_LEFT, 10, 1},
  {"three failures that only a random round has", fail_at_rare_choice, ALLOCATOR_STRESS_WRONG_RESULT, {ALLOCATOR_ROUND_RANDOM, 0, 0, 0}, 1, ALLOCATOR_NO_MISTAKE, 0, 0},
  {"an old pointer is read", read_old_block, ALLOCATOR_STRESS_WRONG_RESULT, {ALLOCATOR_ROUND_NONE, 0, 0, 1}, 0, ALLOCATOR_NO_MISTAKE, 0, 0},
  {"one byte too many", write_one_byte_too_many, ALLOCATOR_STRESS_MISTAKE, {ALLOCATOR_ROUND_NONE, 0, 0, 1}, 0, ALLOCATOR_WRITTEN_BEHIND, 13, 2},
  {"three blocks are lost", lose_three_blocks, ALLOCATOR_STRESS_BLOCK_LEFT, {ALLOCATOR_ROUND_NONE, 0, 0, 0}, 0, ALLOCATOR_BLOCK_LEFT, 10, 1},
  {"a block is lost after its new size", lose_resized_block, ALLOCATOR_STRESS_BLOCK_LEFT, {ALLOCATOR_ROUND_NONE, 0, 0, 0}, 0, ALLOCATOR_BLOCK_LEFT, 30, 2},
  {"a block is freed twice", free_block_twice, ALLOCATOR_STRESS_MISTAKE, {ALLOCATOR_ROUND_NONE, 0, 0, 0}, 0, ALLOCATOR_UNKNOWN_BLOCK, 0, 0},
  {"a failure is hidden", hide_failure, ALLOCATOR_STRESS_WRONG_RESULT, {ALLOCATOR_ROUND_ONE, 2, 0, 0}, 2, ALLOCATOR_NO_MISTAKE, 0, 0},
  {"a failure without a reason", fail_without_reason, ALLOCATOR_STRESS_NO_REASON, {ALLOCATOR_ROUND_NONE, 0, 0, 0}, 0, ALLOCATOR_NO_MISTAKE, 0, 0},
  {"a result that there isn't", give_unknown_result, ALLOCATOR_STRESS_WRONG_RESULT, {ALLOCATOR_ROUND_NONE, 0, 0, 0}, 0, ALLOCATOR_NO_MISTAKE, 0, 0},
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
 *   The stress allocator, or NULL when the job has no memory to ask for.
 */
static void prepare_job(struct job_context *context, struct allocator_stress *stress) {
  memset(context, 0, sizeof(*context));
  context->functions = allocator_stress_functions(stress);
  context->wanted_size = 100;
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
 * Work out the random rounds of a job without the library, and put them behind a text.
 *
 * @param char *text
 *   The text, which has room for LOG_SIZE characters.
 * @param const struct right_job *job
 *   The job.
 * @param size_t seed
 *   The start number of the first round.
 */
static void add_random_rounds(char *text, const struct right_job *job, size_t seed) {
  size_t length = strlen(text);
  size_t chance = 2;
  for (size_t i = 0; i < RANDOM_ROUNDS; i++) {
    text[length] = ' ';
    length++;
    int is_failed = 0;
    for (size_t j = 0; j < job->request_count && (is_failed == 0 || job->is_stopping == 0); j++) {
      uint64_t number = prng_child_seed(seed + i, j);
      text[length] = '.';
      if (number % chance == 0) {
        text[length] = 'x';
        is_failed = 1;
      }
      length++;
    }
    chance *= 2;
    if (chance > job->rarest_chance) {
      chance = 2;
    }
  }
  text[length] = '\0';
}

/**
 * Write the rounds of one half of a run.
 *
 * @param char *text
 *   The text, which gets them behind what is there.
 * @param const struct right_job *job
 *   The job.
 */
static void add_half(char *text, const struct right_job *job) {
  add_rounds(text, job->first_rounds);
  add_random_rounds(text, job, SEED);
  add_rounds(text, job->last_rounds);
}

/**
 * Run a right job, and compare each of its rounds with those by hand. A block from
 * before the run is in use all the time.
 *
 * @param const struct right_job *job
 *   The job.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_right_job(const struct right_job *job) {
  static struct job_context context;
  static char expected_log[LOG_SIZE];
  struct allocator_counter counter;
  struct allocator_stress stress;
  const struct allocator *plain = plain_allocator();
  int start_failures = allocator_counter_start(&counter, plain);
  struct allocator counting = allocator_counter_functions(&counter);
  memset(&stress, 0x5A, sizeof(stress));
  start_failures += allocator_stress_start(&stress, &counting);
  allocator_stress_set_seed(&stress, SEED);
  prepare_job(&context, &stress);
  void *earlier_block = context.functions.allocate(5000, context.functions.context);
  if (start_failures > 0 || earlier_block == NULL) {
    return unit_test_report("a right job starts", 0, job->name);
  }
  struct allocator_stress_report report = allocator_stress_run(&stress, job->job, &context, job->most_rounds);

  // After the run, nothing fails any more, and no block has guards.
  allocator_counter_limit_block(&counter, 100);
  void *later_block = context.functions.allocate(100, context.functions.context);
  int is_over = later_block != NULL;
  if (is_over == 1) {
    context.functions.release(later_block, context.functions.context);
  }
  context.functions.release(earlier_block, context.functions.context);
  expected_log[0] = '\0';
  add_half(expected_log, job);
  add_half(expected_log, job);

  int is_same_log = strcmp(context.log, expected_log) == 0;
  int is_measured = report.request_count == job->request_count && report.peak == job->peak;
  int is_counted = report.round_count == job->round_count && report.left_out_count == job->left_out_count;
  size_t left_count = allocator_counter_blocks(&counter);
  int failure_count = unit_test_report("each round is as worked out by hand", is_same_log, job->name);
  failure_count += unit_test_report("a right job has no problem", report.problem == ALLOCATOR_STRESS_NO_PROBLEM && report.problem_count == 0, job->name);
  failure_count += unit_test_report("the requests and the peak", is_measured, job->name);
  failure_count += unit_test_report("the number of rounds", is_counted && context.run_count == job->round_count, job->name);
  failure_count += unit_test_report("the source has every block back", left_count == 0 && report.done_count == 0, job->name);
  failure_count += unit_test_report("the next block comes from the source", is_over, job->name);
  return failure_count;
}

/**
 * Compare a report with what it has to say about a wrong job.
 *
 * @param const struct allocator_stress_report *report
 *   The report.
 * @param const struct wrong_job *job
 *   The job.
 *
 * @return int
 *   1 when it is right; otherwise 0.
 */
static int is_right_report(const struct allocator_stress_report *report, const struct wrong_job *job) {
  int is_right_round = report->round.kind == job->round.kind && report->round.is_strict == job->round.is_strict;
  if (job->round.kind != ALLOCATOR_ROUND_RANDOM) {
    is_right_round = is_right_round && report->round.first == job->round.first && report->round.second == job->round.second;
  }
  const struct allocator_finding *finding = &report->finding;
  int is_right_finding = finding->mistake == job->mistake && finding->size == job->size && finding->request_number == job->block_request;
  int is_right_problem = report->problem == job->problem && report->request_number == job->request_number;
  return is_right_round && is_right_finding && is_right_problem;
}

/**
 * Run a wrong job, and then the round of its report alone.
 *
 * @param const struct wrong_job *job
 *   The job.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_wrong_job(const struct wrong_job *job) {
  static unsigned char memory[ARENA_SIZE];
  static struct job_context context;
  struct allocator_arena arena;
  struct allocator_stress stress;
  memset(memory, 0, sizeof(memory));
  int start_failures = allocator_arena_start(&arena, memory, sizeof(memory));
  struct allocator pieces = allocator_arena_functions(&arena);
  start_failures += allocator_stress_start(&stress, &pieces);
  allocator_stress_set_seed(&stress, SEED);
  prepare_job(&context, &stress);
  struct allocator_stress_report report = allocator_stress_run(&stress, job->job, &context, MOST_ROUNDS);
  int is_right = is_right_report(&report, job);
  int failure_count = unit_test_report("the report names the problem", start_failures == 0 && is_right == 1, job->name);
  size_t problem_count = report.problem_count;

  report = allocator_stress_repeat(&stress, job->job, &context, &report.round);
  is_right = is_right_report(&report, job);
  failure_count += unit_test_report("its round alone shows it again", is_right, job->name);
  failure_count += unit_test_report("the rounds with a problem are counted", problem_count >= 1 && report.problem_count == 1 && report.round_count == 1, job->name);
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
 * @return int
 *   The number of tests that failed.
 */
static int test_second_way(void) {
  const struct allocator *plain = plain_allocator();
  static struct job_context context;
  struct allocator_stress stress;
  int start_status = allocator_stress_start(&stress, plain);
  allocator_stress_set_seed(&stress, SEED);
  prepare_job(&context, &stress);
  struct allocator_stress_report report = allocator_stress_run(&stress, use_second_way, &context, MOST_ROUNDS);
  size_t done_count = count_second_ways(context.log);
  int is_right = report.problem == ALLOCATOR_STRESS_NO_PROBLEM && report.round_count == 212;
  int failure_count = unit_test_report("a job with a second way", start_status == 0 && is_right, "it is no problem");
  failure_count += unit_test_report("a job with a second way", report.done_count == done_count && done_count > 6, "the report counts how often it was used");
  const struct allocator_round one_failure = {ALLOCATOR_ROUND_ONE, 1, 0, 0};
  report = allocator_stress_repeat(&stress, use_second_way, &context, &one_failure);
  failure_count += unit_test_report("a job with a second way", report.done_count == 1 && report.request_count == 2 && report.peak == 10, "one round alone counts it too");
  return failure_count;
}

/**
 * Run jobs that don't do the same each time.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_not_the_same(void) {
  const struct allocator *plain = plain_allocator();
  static struct job_context context;
  struct allocator_stress stress;
  int failure_count = 0;
  for (size_t i = 0; i < sizeof(changes) / sizeof(changes[0]); i++) {
    int start_status = allocator_stress_start(&stress, plain);
    allocator_stress_set_seed(&stress, SEED);
    prepare_job(&context, &stress);
    context.full_run_count = changes[i].full_run_count;
    context.later_block_count = changes[i].later_block_count;
    struct allocator_stress_report less = allocator_stress_run(&stress, ask_less_later, &context, MOST_ROUNDS);
    int is_right_place = less.round.kind == changes[i].kind && less.round.first == changes[i].first && less.round.second == changes[i].second;
    int is_told = start_status == 0 && less.problem == ALLOCATOR_STRESS_NOT_THE_SAME;
    failure_count += unit_test_report("a job that asks for less later", is_told && is_right_place, changes[i].name);
  }
  struct allocator_stress_report report;
  const struct allocator_round third_request = {ALLOCATOR_ROUND_ONE, 3, 0, 0};
  report = allocator_stress_repeat(&stress, ask_less_later, &context, &third_request);
  failure_count += unit_test_report("a job that asks for less later", report.problem == ALLOCATOR_STRESS_NO_PROBLEM && report.request_number == 0, "one round alone is no problem");

  prepare_job(&context, &stress);
  report = allocator_stress_run(&stress, ask_more_later, &context, MOST_ROUNDS);
  int is_right_round = report.round.kind == ALLOCATOR_ROUND_NONE && report.round.is_strict == 1;
  failure_count += unit_test_report("a job that asks for more later", report.problem == ALLOCATOR_STRESS_NOT_THE_SAME && is_right_round, "the other peak is told");
  return failure_count;
}

/**
 * Use a source that never gives a block of more than 5,000 bytes.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_small_source(void) {
  static struct job_context context;
  struct allocator_counter counter;
  struct allocator_stress stress;
  const struct allocator *plain = plain_allocator();
  int start_failures = allocator_counter_start(&counter, plain);
  allocator_counter_limit_block(&counter, 5000);
  struct allocator small_functions = allocator_counter_functions(&counter);
  start_failures += allocator_stress_start(&stress, &small_functions);
  allocator_stress_set_seed(&stress, SEED);
  prepare_job(&context, &stress);
  context.wanted_size = 5001;
  struct allocator_stress_report report = allocator_stress_run(&stress, use_second_way, &context, MOST_ROUNDS);
  int is_right = report.problem == ALLOCATOR_STRESS_NO_PROBLEM && report.request_count == 2 && report.round_count == 218;
  int failure_count = unit_test_report("a request that the source never grants", start_failures == 0 && is_right, "the job takes its second way in each round");

  prepare_job(&context, &stress);
  context.wanted_size = 5000;
  report = allocator_stress_run(&stress, use_second_way, &context, MOST_ROUNDS);
  is_right = report.problem == ALLOCATOR_STRESS_NOT_RUN && report.round.is_strict == 1 && report.request_number == 1;
  failure_count += unit_test_report("a request that the source never grants", is_right, "there is no room for the guards of the strict allocator");
  return failure_count;
}

/**
 * Make each request of the stress allocator to its own source fail, one after the
 * other.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_failing_source(void) {
  static struct job_context context;
  struct allocator_counter counter;
  struct allocator_stress stress;
  const struct allocator *plain = plain_allocator();
  int start_failures = allocator_counter_start(&counter, plain);
  struct allocator counting = allocator_counter_functions(&counter);
  start_failures += allocator_stress_start(&stress, &counting);
  allocator_stress_set_seed(&stress, SEED);
  size_t refused_count = 0;
  size_t wrong_count = 0;
  size_t round_sum = 0;
  for (size_t i = 1; i <= 1000; i++) {
    prepare_job(&context, &stress);
    allocator_counter_fail_once(&counter, i);
    struct allocator_stress_report report = allocator_stress_run(&stress, use_two_blocks, &context, MOST_ROUNDS);
    allocator_counter_fail_none(&counter);
    size_t left_count = allocator_counter_blocks(&counter);
    refused_count += report.problem == ALLOCATOR_STRESS_NOT_RUN;
    wrong_count += report.problem != ALLOCATOR_STRESS_NOT_RUN && report.problem != ALLOCATOR_STRESS_NO_PROBLEM;
    wrong_count += left_count != 0;
    round_sum += report.round_count;
  }
  int failure_count = unit_test_report("a source without memory", start_failures == 0 && wrong_count == 0, "a right job has no other problem, and nothing is left");
  failure_count += unit_test_report("a source without memory", refused_count == 10, "the runs that can't go on say so");
  failure_count += unit_test_report("a source without memory", round_sum < 1000 * 220, "and it stops then");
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
 * @return int
 *   0 when it does; otherwise 1.
 */
static int check_not_run(const struct allocator_stress_report *report, const char *function, const char *name) {
  int is_told = report->problem == ALLOCATOR_STRESS_NOT_RUN && report->problem_count == 1;
  return unit_test_report(function, is_told, name);
}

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
  {"a kind that doesn't exist", {(enum allocator_round_kind)7, 1, 2, 0}},
  {"the request 0", {ALLOCATOR_ROUND_ONE, 0, 0, 0}},
  {"the request 0, and all after it", {ALLOCATOR_ROUND_ONE_AND_ALL, 0, 0, 0}},
  {"the requests 0 and 1", {ALLOCATOR_ROUND_TWO, 0, 1, 0}},
  {"the requests 1 and 0", {ALLOCATOR_ROUND_TWO, 1, 0, 0}},
  {"the same request twice", {ALLOCATOR_ROUND_TWO, 1, 1, 0}},
  {"a chance of 1 in 0", {ALLOCATOR_ROUND_RANDOM, 1, 0, 0}},
};

/**
 * Repeat each round that can't be played, and a right one with a job that asks for no
 * memory.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_wrong_rounds(void) {
  static struct job_context context;
  struct allocator_stress stress;
  const struct allocator *plain = plain_allocator();
  int start_status = allocator_stress_start(&stress, plain);
  prepare_job(&context, &stress);
  int failure_count = unit_test_report("allocator_stress_start()", start_status == 0, "for the rounds that can't be played");
  for (size_t i = 0; i < sizeof(wrong_rounds) / sizeof(wrong_rounds[0]); i++) {
    struct allocator_stress_report report = allocator_stress_repeat(&stress, use_two_blocks, &context, &wrong_rounds[i].round);
    failure_count += check_not_run(&report, "allocator_stress_repeat()", wrong_rounds[i].name);
  }
  failure_count += unit_test_report("allocator_stress_repeat()", context.run_count == 0, "the job never runs then");
  const struct allocator_round usual = {ALLOCATOR_ROUND_NONE, 0, 0, 0};
  struct allocator_stress_report empty_round = allocator_stress_repeat(&stress, use_no_memory, &context, &usual);
  failure_count += check_not_run(&empty_round, "allocator_stress_repeat()", "a job that asks for nothing");
  return failure_count;
}

/**
 * Run a job with the start number of the library, with the same one set, and with
 * another one.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_seed(void) {
  static struct job_context context;
  static char first_log[LOG_SIZE];
  struct allocator_stress stress;
  const struct allocator *plain = plain_allocator();
  int start_status = allocator_stress_start(&stress, plain);
  prepare_job(&context, &stress);
  struct allocator_stress_report first = allocator_stress_run(&stress, use_ten_blocks, &context, MOST_ROUNDS);
  memcpy(first_log, context.log, sizeof(first_log));
  prepare_job(&context, &stress);
  allocator_stress_set_seed(&stress, 1);
  struct allocator_stress_report same = allocator_stress_run(&stress, use_ten_blocks, &context, MOST_ROUNDS);
  int is_same = strcmp(context.log, first_log) == 0;
  prepare_job(&context, &stress);
  allocator_stress_set_seed(&stress, 1000);
  struct allocator_stress_report other = allocator_stress_run(&stress, use_ten_blocks, &context, MOST_ROUNDS);
  int is_other = strcmp(context.log, first_log) != 0;
  int is_right = first.problem_count == 0 && same.problem_count == 0 && other.problem_count == 0;
  int failure_count = unit_test_report("allocator_stress_set_seed()", start_status == 0 && is_right && is_same, "without it, the random rounds start from 1");
  failure_count += unit_test_report("allocator_stress_set_seed()", is_other, "another number gives other rounds");
  return failure_count;
}

/**
 * Start and run without what is needed.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_refusals(void) {
  static struct job_context context;
  struct allocator_stress stress;
  const struct allocator *plain = plain_allocator();
  struct allocator without_release = *plain;
  without_release.release = NULL;
  int start_status = allocator_stress_start(NULL, plain);
  int source_status = allocator_stress_start(&stress, &without_release);
  int failure_count = unit_test_report("allocator_stress_start()", start_status == 1 && source_status == 1, "nothing, and a source that can't free, are refused");
  start_status = allocator_stress_start(&stress, plain);
  allocator_stress_set_seed(&stress, SEED);
  prepare_job(&context, &stress);
  struct allocator_stress_report no_stress = allocator_stress_run(NULL, use_two_blocks, &context, MOST_ROUNDS);
  struct allocator_stress_report no_job = allocator_stress_run(&stress, NULL, &context, MOST_ROUNDS);
  struct allocator_stress_report no_request = allocator_stress_run(&stress, use_no_memory, &context, MOST_ROUNDS);
  struct allocator_stress_report no_rounds = allocator_stress_run(&stress, use_two_blocks, &context, 0);
  failure_count += unit_test_report("allocator_stress_start()", start_status == 0, "it starts after two refusals");
  failure_count += check_not_run(&no_stress, "allocator_stress_run()", "no stress allocator");
  failure_count += check_not_run(&no_job, "allocator_stress_run()", "no job");
  failure_count += check_not_run(&no_rounds, "allocator_stress_run()", "no round");
  failure_count += check_not_run(&no_request, "allocator_stress_run()", "a job that asks for nothing");

  const struct allocator_round usual = {ALLOCATOR_ROUND_NONE, 0, 0, 0};
  no_stress = allocator_stress_repeat(NULL, use_two_blocks, &context, &usual);
  no_job = allocator_stress_repeat(&stress, NULL, &context, &usual);
  struct allocator_stress_report no_round = allocator_stress_repeat(&stress, use_two_blocks, &context, NULL);
  failure_count += check_not_run(&no_stress, "allocator_stress_repeat()", "no stress allocator");
  failure_count += check_not_run(&no_job, "allocator_stress_repeat()", "no job");
  failure_count += check_not_run(&no_round, "allocator_stress_repeat()", "no round");
  failure_count += unit_test_report("allocator_stress_repeat()", context.run_count == 0, "the job never ran");
  return failure_count;
}

/**
 * Look at the numbers of a finding when an earlier request of its round failed.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_finding_numbers(void) {
  static unsigned char memory[ARENA_SIZE];
  static struct job_context context;
  struct allocator_arena arena;
  struct allocator_stress stress;
  int start_failures = allocator_arena_start(&arena, memory, sizeof(memory));
  struct allocator pieces = allocator_arena_functions(&arena);
  start_failures += allocator_stress_start(&stress, &pieces);
  prepare_job(&context, &stress);
  const struct allocator_round first_fails = {ALLOCATOR_ROUND_ONE, 1, 0, 1};
  struct allocator_stress_report report = allocator_stress_repeat(&stress, write_one_byte_too_many, &context, &first_fails);
  int is_right = report.finding.mistake == ALLOCATOR_WRITTEN_BEHIND && report.finding.request_number == 2;
  int failure_count = unit_test_report("the request of a mistake", start_failures == 0 && is_right, "one that failed before it counts too");

  const struct allocator_round strict_round = {ALLOCATOR_ROUND_NONE, 0, 0, 1};
  report = allocator_stress_repeat(&stress, free_block_twice, &context, &strict_round);
  is_right = report.finding.mistake == ALLOCATOR_USED_AFTER_FREE && report.finding.size == 40 && report.finding.request_number == 1;
  failure_count += unit_test_report("a block that is freed twice", is_right, "the strict allocator still knows it");

  report = allocator_stress_repeat(&stress, lose_damaged_block, &context, &strict_round);
  is_right = report.problem == ALLOCATOR_STRESS_MISTAKE && report.finding.mistake == ALLOCATOR_WRITTEN_BEHIND;
  failure_count += unit_test_report("a damaged block that is left", is_right, "the damage goes first");
  report = allocator_stress_repeat(&stress, use_two_blocks, &context, &strict_round);
  failure_count += unit_test_report("a damaged block that is left", report.problem == ALLOCATOR_STRESS_NO_PROBLEM, "a later round isn't blamed for it");
  return failure_count;
}

/**
 * Play rounds with a limit that the job reaches to the byte.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_exact_limits(void) {
  const struct allocator *plain = plain_allocator();
  static const struct allocator_round rounds[] = {{ALLOCATOR_ROUND_TOTAL, 30, 0, 0}, {ALLOCATOR_ROUND_TOTAL, 29, 0, 0}, {ALLOCATOR_ROUND_BLOCK, 20, 0, 0}, {ALLOCATOR_ROUND_BLOCK, 19, 0, 0}};
  static struct job_context context;
  struct allocator_stress stress;
  int start_status = allocator_stress_start(&stress, plain);
  prepare_job(&context, &stress);
  size_t failed_requests[4];
  for (size_t i = 0; i < 4; i++) {
    struct allocator_stress_report report = allocator_stress_repeat(&stress, use_two_blocks, &context, &rounds[i]);
    failed_requests[i] = report.request_number;
  }
  int failure_count = unit_test_report("a limit for the total", start_status == 0 && failed_requests[0] == 0 && failed_requests[1] == 2, "the job may reach it, but not pass it");
  failure_count += unit_test_report("a limit for a block", failed_requests[2] == 0 && failed_requests[3] == 2, "a block may reach it, but not pass it");
  return failure_count;
}

/**
 * Let a job change a block that was there before the run.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_earlier_block(void) {
  const struct allocator *plain = plain_allocator();
  static struct job_context context;
  struct allocator_stress stress;
  int start_status = allocator_stress_start(&stress, plain);
  prepare_job(&context, &stress);
  context.earlier_block = context.functions.allocate(50, context.functions.context);
  if (start_status != 0 || context.earlier_block == NULL) {
    return unit_test_report("a block from before the run", 0, "it is there");
  }
  const struct allocator_round usual = {ALLOCATOR_ROUND_NONE, 0, 0, 0};
  struct allocator_stress_report report = allocator_stress_repeat(&stress, resize_earlier_block, &context, &usual);
  int is_right = report.problem == ALLOCATOR_STRESS_NO_PROBLEM && report.request_count == 1 && report.peak == 50;
  context.functions.release(context.earlier_block, context.functions.context);
  return unit_test_report("a block from before the run", is_right, "the job doesn't have to free it, and only its new bytes count");
}

/**
 * Hand a stress allocator an address outside of a run that it never gave.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_unknown_block(void) {
  struct allocator_strict strict;
  struct allocator_stress stress;
  const struct allocator *plain = plain_allocator();
  int start_failures = allocator_strict_start(&strict, plain, 0);
  struct allocator strict_functions = allocator_strict_functions(&strict);
  start_failures += allocator_stress_start(&stress, &strict_functions);
  struct allocator functions = allocator_stress_functions(&stress);
  int number = 0;
  void *resized = functions.resize(&number, 100, functions.context);
  functions.release(&number, functions.context);
  size_t mistake_count = allocator_strict_finish(&strict);
  return unit_test_report("an address that is no block", start_failures == 0 && resized == NULL && mistake_count == 2, "outside of a run, the source gets it");
}

/** {@inheritdoc} */
int run_stress_unit_tests(void) {
  int failure_count = 0;
  for (size_t i = 0; i < sizeof(right_jobs) / sizeof(right_jobs[0]); i++) {
    failure_count += test_right_job(&right_jobs[i]);
  }
  for (size_t i = 0; i < sizeof(wrong_jobs) / sizeof(wrong_jobs[0]); i++) {
    failure_count += test_wrong_job(&wrong_jobs[i]);
  }
  failure_count += test_second_way();
  failure_count += test_not_the_same();
  failure_count += test_small_source();
  failure_count += test_failing_source();
  failure_count += test_refusals();
  failure_count += test_wrong_rounds();
  failure_count += test_seed();
  failure_count += test_finding_numbers();
  failure_count += test_exact_limits();
  failure_count += test_earlier_block();
  failure_count += test_unknown_block();
  if (failure_count > 0) {
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
