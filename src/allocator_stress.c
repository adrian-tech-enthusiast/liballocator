/**
 * @file allocator_stress.c
 * @brief Run a job many times, each time with other failures, and report the first round
 * that ended in the wrong way.
 */

#include "../include/allocator_stress.h"
#include "stress_round.h"

/**
 * How many rounds with random failures there are.
 */
#define RANDOM_ROUNDS 100

/**
 * What the functions of one run share.
 */
struct stress_run {

  /**
   * The stress allocator.
   *
   * @var struct allocator_stress *stress.
   */
  struct allocator_stress *stress;

  /**
   * The job.
   *
   * @var allocator_job job.
   */
  allocator_job job;

  /**
   * Handed to it as it is.
   *
   * @var void *context.
   */
  void *context;

  /**
   * The most rounds of a kind.
   *
   * @var size_t most_rounds.
   */
  size_t most_rounds;

  /**
   * 1 when the blocks come from the strict allocator now; otherwise 0.
   *
   * @var int is_strict.
   */
  int is_strict;

  /**
   * 1 when the run can't go on; otherwise 0.
   *
   * @var int is_over.
   */
  int is_over;

  /**
   * What the first rounds write down for the others.
   *
   * @var struct allocator_stress_lists lists.
   */
  struct allocator_stress_lists lists;

  /**
   * What the run has shown so far.
   *
   * @var struct allocator_stress_report report.
   */
  struct allocator_stress_report report;
};

/**
 * Give a report of no round.
 *
 * @return struct allocator_stress_report
 *   The report, without a problem.
 */
static struct allocator_stress_report empty_report(void) {
  struct allocator_stress_report report = {
    .problem = ALLOCATOR_STRESS_NO_PROBLEM,
    .round = {ALLOCATOR_ROUND_NONE, 0, 0, 0},
    .finding = {ALLOCATOR_NO_MISTAKE, NULL, 0, 0},
  };
  return report;
}

/**
 * Give the report of a run or a round that can't start.
 *
 * @return struct allocator_stress_report
 *   The report. It counts one problem, so a test that asks only for the count fails.
 */
static struct allocator_stress_report not_run_report(void) {
  struct allocator_stress_report report = empty_report();
  report.problem = ALLOCATOR_STRESS_NOT_RUN;
  report.problem_count = 1;
  return report;
}

/**
 * Write a problem into a report. Only the first one is described.
 *
 * @param struct allocator_stress_report *report
 *   The report.
 * @param const struct allocator_stress *stress
 *   The stress allocator, after the round.
 * @param enum allocator_stress_problem problem
 *   The problem, or ALLOCATOR_STRESS_NO_PROBLEM.
 */
static void report_add_problem(struct allocator_stress_report *report, const struct allocator_stress *stress, enum allocator_stress_problem problem) {
  if (problem == ALLOCATOR_STRESS_NO_PROBLEM) {
    return;
  }
  report->problem_count++;
  if (report->problem_count == 1) {
    report->problem = problem;
    report->round = stress->round;
    report->request_number = stress->first_failed;
    report->finding = stress->finding;
  }
}

/**
 * Count a round in a report, and also as done when the job did all its work although a
 * request failed.
 *
 * @param struct allocator_stress_report *report
 *   The report.
 * @param const struct allocator_stress *stress
 *   The stress allocator, after the round.
 * @param enum allocator_job_result result
 *   What the job said about itself.
 */
static void report_count_round(struct allocator_stress_report *report, const struct allocator_stress *stress, enum allocator_job_result result) {
  report->round_count++;
  if (result == ALLOCATOR_JOB_DONE && stress->first_failed > 0) {
    report->done_count++;
  }
}

/**
 * Give the number of requests in the last round.
 *
 * @param const struct allocator_stress *stress
 *   The stress allocator, after the round.
 *
 * @return size_t
 *   The number of requests.
 */
static size_t allocator_stress_requests_of_round(const struct allocator_stress *stress) {
  return stress->request_count - stress->requests_before;
}

/**
 * Tell whether the requests came that a round makes fail.
 *
 * @param const struct allocator_stress *stress
 *   The stress allocator, after the round.
 *
 * @return int
 *   0 when one didn't, although an earlier round had it; otherwise 1.
 */
static int allocator_stress_has_failed_as_planned(const struct allocator_stress *stress) {
  // The source refused something too, so the job took another way.
  if (stress->failed_count > stress->chosen_count) {
    return 1;
  }
  switch (stress->round.kind) {
    case ALLOCATOR_ROUND_ONE:
    case ALLOCATOR_ROUND_ONE_AND_ALL:
      return stress->first_chosen == stress->round.first;
    case ALLOCATOR_ROUND_TWO:
      return stress->first_chosen == stress->round.first && stress->chosen_count == 2;
    case ALLOCATOR_ROUND_TOTAL:
    case ALLOCATOR_ROUND_BLOCK:
      return stress->chosen_count > 0;
    case ALLOCATOR_ROUND_NONE:
    case ALLOCATOR_ROUND_RANDOM:
    default:
      return 1;
  }
}

/**
 * Tell what a round with a failure has shown.
 *
 * @param const struct allocator_stress *stress
 *   The stress allocator, after the round.
 * @param enum allocator_job_result result
 *   What the job said about itself.
 *
 * @return enum allocator_stress_problem
 *   The problem.
 */
static enum allocator_stress_problem allocator_stress_judge_failure(const struct allocator_stress *stress, enum allocator_job_result result) {
  enum allocator_stress_problem problem = allocator_stress_judge(stress, result);
  if (problem == ALLOCATOR_STRESS_NO_PROBLEM && !allocator_stress_has_failed_as_planned(stress)) {
    return ALLOCATOR_STRESS_NOT_THE_SAME;
  }
  return problem;
}

/**
 * Play a round, and write into the report what it has shown.
 *
 * @param struct stress_run *run
 *   The run.
 * @param enum allocator_round_kind kind
 *   What fails.
 * @param size_t first
 *   The first number of its kind, or 0.
 * @param size_t second
 *   The second number of its kind, or 0.
 */
static void run_play_round(struct stress_run *run, enum allocator_round_kind kind, size_t first, size_t second) {
  struct allocator_round round = {.kind = kind, .first = first, .second = second, .is_strict = run->is_strict};
  enum allocator_job_result result = allocator_stress_play(run->stress, &round, run->job, run->context);
  enum allocator_stress_problem problem = allocator_stress_judge_failure(run->stress, result);
  report_add_problem(&run->report, run->stress, problem);
  report_count_round(&run->report, run->stress, result);
}

/**
 * Take as many rounds of a kind as the run may play, and count the others as left out.
 *
 * @param struct stress_run *run
 *   The run.
 * @param size_t count
 *   How many there are.
 *
 * @return size_t
 *   How many are played.
 */
static size_t run_take_rounds(struct stress_run *run, size_t count) {
  if (count <= run->most_rounds) {
    return count;
  }
  run->report.left_out_count += count - run->most_rounds;
  return run->most_rounds;
}

/**
 * Give one of the rounds that are played, when they are taken evenly from all: the
 * first and the last one are among them.
 *
 * @param size_t count
 *   How many rounds there are.
 * @param size_t taken_count
 *   How many of them are played: 1 or more.
 * @param size_t index
 *   Which one of those that are played, from 0.
 *
 * @return size_t
 *   Which one of all it is, from 0.
 */
static size_t pick_round(size_t count, size_t taken_count, size_t index) {
  if (index == 0) {
    return 0;
  }
  // index * (count - 1) / (taken_count - 1), without a product that doesn't fit.
  size_t step = (count - 1) / (taken_count - 1);
  size_t rest = (count - 1) % (taken_count - 1);
  return index * step + index * rest / (taken_count - 1);
}

/**
 * Store what the first round of the run has counted. All later rounds are compared with
 * it.
 *
 * @param struct stress_run *run
 *   The run.
 */
static void run_store_first_numbers(struct stress_run *run) {
  run->report.request_count = allocator_stress_requests_of_round(run->stress);
  run->report.peak = run->stress->peak;
}

/**
 * Tell whether the last round had the requests and the peak of the first one.
 *
 * @param const struct stress_run *run
 *   The run.
 *
 * @return int
 *   1 when it had; otherwise 0.
 */
static int run_is_same_as_first(const struct stress_run *run) {
  size_t request_count = allocator_stress_requests_of_round(run->stress);
  return request_count == run->report.request_count && run->stress->peak == run->report.peak;
}

/**
 * Tell what a round has shown in which nothing had to fail.
 *
 * @param const struct stress_run *run
 *   The run.
 * @param enum allocator_job_result result
 *   What the job said about itself.
 *
 * @return enum allocator_stress_problem
 *   The problem. It is ALLOCATOR_STRESS_NOT_RUN when the job asked for no memory, when
 *   the source refused some and the job took another way, or when there was none for the
 *   lists.
 */
static enum allocator_stress_problem run_judge_first_round(const struct stress_run *run, enum allocator_job_result result) {
  int is_same = run_is_same_as_first(run);
  int is_stopped = result == ALLOCATOR_JOB_FAILED || is_same == 0;
  if (run->stress->first_failed > 0 && is_stopped != 0) {
    return ALLOCATOR_STRESS_NOT_RUN;
  }
  if (run->report.request_count == 0 || run->lists.is_incomplete != 0) {
    return ALLOCATOR_STRESS_NOT_RUN;
  }
  enum allocator_stress_problem problem = allocator_stress_judge(run->stress, result);
  if (problem == ALLOCATOR_STRESS_NO_PROBLEM && is_same == 0) {
    return ALLOCATOR_STRESS_NOT_THE_SAME;
  }
  return problem;
}

/**
 * Play the first round, in which nothing fails.
 *
 * @param struct stress_run *run
 *   The run. It is over when the job got too little memory, or asked for none.
 */
static void run_play_first_round(struct stress_run *run) {
  struct allocator_round round = {.kind = ALLOCATOR_ROUND_NONE, .is_strict = run->is_strict};

  // The round with the strict allocator is a repetition: its numbers are there already.
  if (run->is_strict == 0) {
    run->stress->lists = &run->lists;
  }
  enum allocator_job_result result = allocator_stress_play(run->stress, &round, run->job, run->context);
  run->stress->lists = NULL;
  if (run->is_strict == 0) {
    run_store_first_numbers(run);
  }
  enum allocator_stress_problem problem = run_judge_first_round(run, result);
  if (problem == ALLOCATOR_STRESS_NOT_RUN) {
    run->is_over = 1;
  }
  report_add_problem(&run->report, run->stress, problem);
  report_count_round(&run->report, run->stress, result);
}

/**
 * Give how many requests came after one of the last round.
 *
 * @param const struct allocator_stress *stress
 *   The stress allocator, after the round.
 * @param size_t request
 *   The number of the request.
 *
 * @return size_t
 *   The number of later ones; 0 also when the job didn't come so far.
 */
static size_t allocator_stress_later_requests(const struct allocator_stress *stress, size_t request) {
  size_t last_request = allocator_stress_requests_of_round(stress);
  if (last_request < request) {
    return 0;
  }
  return last_request - request;
}

/**
 * Write down how many requests came after the one that failed.
 *
 * @param struct stress_run *run
 *   The run. It is over when there is no memory for the number.
 * @param size_t request
 *   The number of the request that failed.
 */
static void run_write_later_count(struct stress_run *run, size_t request) {
  size_t later_count = allocator_stress_later_requests(run->stress, request);
  int status = allocator_number_list_add(&run->lists.later_counts, later_count, &run->stress->source);
  if (status != 0) {
    report_add_problem(&run->report, run->stress, ALLOCATOR_STRESS_NOT_RUN);
    run->is_over = 1;
  }
}

/**
 * Play the rounds in which one request fails, and write down how many come after it.
 *
 * @param struct stress_run *run
 *   The run. It is over when there is no memory for that.
 */
static void run_play_single_failures(struct stress_run *run) {
  size_t request_count = run->report.request_count;
  size_t taken_count = run_take_rounds(run, request_count);
  run->lists.later_counts.count = 0;
  for (size_t i = 0; i < taken_count && run->is_over == 0; i++) {
    size_t request = pick_round(request_count, taken_count, i) + 1;
    run_play_round(run, ALLOCATOR_ROUND_ONE, request, 0);
    run_write_later_count(run, request);
  }
}

/**
 * Play the rounds in which one request fails, and all after it.
 *
 * @param struct stress_run *run
 *   The run.
 */
static void run_play_lasting_failures(struct stress_run *run) {
  size_t request_count = run->report.request_count;
  size_t taken_count = run_take_rounds(run, request_count);
  for (size_t i = 0; i < taken_count; i++) {
    size_t first = pick_round(request_count, taken_count, i) + 1;
    run_play_round(run, ALLOCATOR_ROUND_ONE_AND_ALL, first, 0);
  }
}

/**
 * Where a pair of requests stands. All pairs stand in one row, and those with the same
 * first request together, as one group.
 */
struct pair_position {

  /**
   * The group, from 0.
   *
   * @var size_t group.
   */
  size_t group;

  /**
   * The number of pairs before the group.
   *
   * @var size_t group_start.
   */
  size_t group_start;
};

/**
 * Go on to the group of a pair.
 *
 * @param struct pair_position *position
 *   The position of an earlier pair, or 0 for the start of the row.
 * @param const struct allocator_number_list *group_sizes
 *   How many pairs each group has.
 * @param size_t pair
 *   The pair, from 0.
 */
static void pair_position_go_to(struct pair_position *position, const struct allocator_number_list *group_sizes, size_t pair) {
  while (pair - position->group_start >= group_sizes->numbers[position->group]) {
    position->group_start += group_sizes->numbers[position->group];
    position->group++;
  }
}

/**
 * Play the rounds in which two requests fail: one that failed alone before, and one
 * that came after it then.
 *
 * @param struct stress_run *run
 *   The run.
 */
static void run_play_double_failures(struct stress_run *run) {
  const struct allocator_number_list *later_counts = &run->lists.later_counts;
  size_t pair_count = allocator_number_list_sum(later_counts);
  size_t taken_count = run_take_rounds(run, pair_count);
  struct pair_position position = {.group = 0, .group_start = 0};
  for (size_t i = 0; i < taken_count; i++) {
    size_t pair = pick_round(pair_count, taken_count, i);
    pair_position_go_to(&position, later_counts, pair);
    size_t first = pick_round(run->report.request_count, later_counts->count, position.group) + 1;
    size_t steps_behind_first = 1 + pair - position.group_start;
    run_play_round(run, ALLOCATOR_ROUND_TWO, first, first + steps_behind_first);
  }
}

/**
 * Play the rounds in which requests fail at random: one in 2 of them, then one in 4, and
 * so on until about one in the whole job fails, and then from the start again.
 *
 * @param struct stress_run *run
 *   The run.
 */
static void run_play_random_failures(struct stress_run *run) {
  size_t chance = 2;
  for (size_t i = 0; i < RANDOM_ROUNDS; i++) {
    run_play_round(run, ALLOCATOR_ROUND_RANDOM, run->stress->seed + i, chance);
    chance = (chance < run->report.request_count) ? chance * 2 : 2;
  }
}

/**
 * Play the rounds with a limit: one byte less than each number of a list, from the
 * largest one down.
 *
 * @param struct stress_run *run
 *   The run.
 * @param enum allocator_round_kind kind
 *   What the limit is for.
 * @param const struct allocator_number_list *list
 *   The numbers.
 */
static void run_play_limits(struct stress_run *run, enum allocator_round_kind kind, const struct allocator_number_list *list) {
  size_t taken_count = run_take_rounds(run, list->count);
  for (size_t i = 0; i < taken_count; i++) {
    size_t place = list->count - 1 - pick_round(list->count, taken_count, i);
    run_play_round(run, kind, list->numbers[place] - 1, 0);
  }
}

/**
 * Play each kind of round, until the run is over.
 *
 * @param struct stress_run *run
 *   The run.
 */
static void run_play_every_kind(struct stress_run *run) {
  run_play_first_round(run);
  if (run->is_over == 0) {
    run_play_single_failures(run);
  }
  if (run->is_over != 0) {
    return;
  }
  run_play_lasting_failures(run);
  run_play_double_failures(run);
  run_play_random_failures(run);
  run_play_limits(run, ALLOCATOR_ROUND_TOTAL, &run->lists.peaks);
  run_play_limits(run, ALLOCATOR_ROUND_BLOCK, &run->lists.sizes);
}

/**
 * Start the lists of a run, without a number.
 *
 * @param struct allocator_stress_lists *lists
 *   The lists.
 */
static void allocator_stress_lists_start(struct allocator_stress_lists *lists) {
  allocator_number_list_start(&lists->sizes);
  allocator_number_list_start(&lists->peaks);
  allocator_number_list_start(&lists->later_counts);
  lists->is_incomplete = 0;
}

/**
 * Give the memory of the lists back.
 *
 * @param struct allocator_stress_lists *lists
 *   The lists.
 * @param const struct allocator *source
 *   Where their memory came from.
 */
static void allocator_stress_lists_free(struct allocator_stress_lists *lists, const struct allocator *source) {
  allocator_number_list_free(&lists->sizes, source);
  allocator_number_list_free(&lists->peaks, source);
  allocator_number_list_free(&lists->later_counts, source);
}

/** {@inheritdoc} */
struct allocator_stress_report allocator_stress_run(struct allocator_stress *stress, allocator_job job, void *context, size_t most_rounds) {
  if (stress == NULL || job == NULL || most_rounds == 0) {
    return not_run_report();
  }
  struct stress_run run = {.stress = stress, .job = job, .context = context, .most_rounds = most_rounds};
  run.report = empty_report();
  allocator_stress_lists_start(&run.lists);
  run_play_every_kind(&run);

  // Once more, with blocks from the strict allocator.
  if (run.is_over == 0) {
    run.is_strict = 1;
    run_play_every_kind(&run);
  }
  allocator_stress_lists_free(&run.lists, &stress->source);
  return run.report;
}

/**
 * Tell whether a round says what has to fail.
 *
 * @param const struct allocator_round *round
 *   The round.
 *
 * @return int
 *   1 when it does; 0 when its kind doesn't exist, or its numbers make no sense.
 */
static int round_is_valid(const struct allocator_round *round) {
  switch (round->kind) {
    case ALLOCATOR_ROUND_NONE:
    case ALLOCATOR_ROUND_TOTAL:
    case ALLOCATOR_ROUND_BLOCK:
      return 1;
    case ALLOCATOR_ROUND_ONE:
    case ALLOCATOR_ROUND_ONE_AND_ALL:
      return round->first != 0;
    case ALLOCATOR_ROUND_TWO:
      return round->first != 0 && round->second != 0 && round->first != round->second;
    case ALLOCATOR_ROUND_RANDOM:
      return round->second != 0;
    default:
      return 0;
  }
}

/**
 * Tell what a round has shown that was played alone.
 *
 * @param const struct allocator_stress *stress
 *   The stress allocator, after the round.
 * @param enum allocator_job_result result
 *   What the job said about itself.
 *
 * @return enum allocator_stress_problem
 *   The problem. It is ALLOCATOR_STRESS_NOT_RUN when there is no other one, and the job
 *   never asked for memory.
 */
static enum allocator_stress_problem allocator_stress_judge_alone(const struct allocator_stress *stress, enum allocator_job_result result) {
  enum allocator_stress_problem problem = allocator_stress_judge(stress, result);
  size_t request_count = allocator_stress_requests_of_round(stress);
  if (problem == ALLOCATOR_STRESS_NO_PROBLEM && request_count == 0) {
    return ALLOCATOR_STRESS_NOT_RUN;
  }
  return problem;
}

/** {@inheritdoc} */
struct allocator_stress_report allocator_stress_repeat(struct allocator_stress *stress, allocator_job job, void *context, const struct allocator_round *round) {
  if (stress == NULL || job == NULL || round == NULL) {
    return not_run_report();
  }
  if (!round_is_valid(round)) {
    return not_run_report();
  }
  struct allocator_stress_report report = empty_report();
  enum allocator_job_result result = allocator_stress_play(stress, round, job, context);
  enum allocator_stress_problem problem = allocator_stress_judge_alone(stress, result);
  report_add_problem(&report, stress, problem);
  report_count_round(&report, stress, result);
  report.round = *round;
  report.request_number = stress->first_failed;
  report.request_count = allocator_stress_requests_of_round(stress);
  report.peak = stress->peak;
  return report;
}
