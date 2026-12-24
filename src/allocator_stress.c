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
   * The start number of the first random round.
   *
   * @var size_t seed.
   */
  size_t seed;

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
  const struct allocator_stress_report report = {
    .problem = ALLOCATOR_STRESS_NO_PROBLEM,
    .round = {ALLOCATOR_ROUND_NONE, 0, 0, 0},
    .finding = {ALLOCATOR_NO_MISTAKE, NULL, 0, 0},
  };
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
static void note_problem(struct allocator_stress_report *report, const struct allocator_stress *stress, enum allocator_stress_problem problem) {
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
 * Tell whether the requests came that a round makes fail.
 *
 * @param const struct allocator_stress *stress
 *   The stress allocator, after the round.
 *
 * @return int
 *   0 when one didn't, although an earlier round had it; otherwise 1.
 */
static int has_failed_as_planned(const struct allocator_stress *stress) {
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
static void play_round(struct stress_run *run, enum allocator_round_kind kind, size_t first, size_t second) {
  const struct allocator_round round = {kind, first, second, run->is_strict};
  enum allocator_job_result result = allocator_stress_play(run->stress, &round, run->job, run->context);
  enum allocator_stress_problem problem = allocator_stress_judge(run->stress, result);
  int is_as_planned = has_failed_as_planned(run->stress);
  if (problem == ALLOCATOR_STRESS_NO_PROBLEM && is_as_planned == 0) {
    problem = ALLOCATOR_STRESS_NOT_THE_SAME;
  }
  note_problem(&run->report, run->stress, problem);
  run->report.round_count++;
  if (result == ALLOCATOR_JOB_DONE && run->stress->first_failed > 0) {
    run->report.done_count++;
  }
}

/**
 * Give how many rounds of a kind are played, and count those that are left out.
 *
 * @param struct stress_run *run
 *   The run.
 * @param size_t count
 *   How many there are.
 *
 * @return size_t
 *   How many are played.
 */
static size_t take_rounds(struct stress_run *run, size_t count) {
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
 * Play the first round of each half, in which nothing fails.
 *
 * @param struct stress_run *run
 *   The run. It is over when the job got too little memory, or asked for none.
 */
static void play_without_failure(struct stress_run *run) {
  const struct allocator_round round = {ALLOCATOR_ROUND_NONE, 0, 0, run->is_strict};
  struct allocator_stress *stress = run->stress;
  if (run->is_strict == 0) {
    stress->lists = &run->lists;
  }
  enum allocator_job_result result = allocator_stress_play(stress, &round, run->job, run->context);
  stress->lists = NULL;
  size_t request_count = stress->request_count - stress->requests_before;
  if (run->is_strict == 0) {
    run->report.request_count = request_count;
    run->report.peak = stress->peak;
  }

  enum allocator_stress_problem problem = allocator_stress_judge(stress, result);
  int is_same = request_count == run->report.request_count && stress->peak == run->report.peak;
  int is_refused = stress->first_failed > 0 && (result == ALLOCATOR_JOB_FAILED || is_same == 0);
  if (request_count == 0 || is_refused || run->lists.is_incomplete) {
    problem = ALLOCATOR_STRESS_NOT_RUN;
    run->is_over = 1;
  }
  if (problem == ALLOCATOR_STRESS_NO_PROBLEM && is_same == 0) {
    problem = ALLOCATOR_STRESS_NOT_THE_SAME;
  }
  note_problem(&run->report, stress, problem);
  run->report.round_count++;
}

/**
 * Play the rounds in which one request fails, and write down how many come after it.
 *
 * @param struct stress_run *run
 *   The run. It is over when there is no memory for that.
 */
static void play_single_failures(struct stress_run *run) {
  size_t request_count = run->report.request_count;
  size_t taken_count = take_rounds(run, request_count);
  run->lists.later_counts.count = 0;
  for (size_t i = 0; i < taken_count; i++) {
    size_t first = pick_round(request_count, taken_count, i) + 1;
    play_round(run, ALLOCATOR_ROUND_ONE, first, 0);
    size_t last = run->stress->request_count - run->stress->requests_before;
    size_t later_count = 0;
    if (last > first) {
      later_count = last - first;
    }
    int status = allocator_number_list_add(&run->lists.later_counts, later_count, &run->stress->source);
    if (status != 0) {
      note_problem(&run->report, run->stress, ALLOCATOR_STRESS_NOT_RUN);
      run->is_over = 1;
      return;
    }
  }
}

/**
 * Play the rounds in which one request fails, and all after it.
 *
 * @param struct stress_run *run
 *   The run.
 */
static void play_lasting_failures(struct stress_run *run) {
  size_t request_count = run->report.request_count;
  size_t taken_count = take_rounds(run, request_count);
  for (size_t i = 0; i < taken_count; i++) {
    size_t first = pick_round(request_count, taken_count, i) + 1;
    play_round(run, ALLOCATOR_ROUND_ONE_AND_ALL, first, 0);
  }
}

/**
 * Play the rounds in which two requests fail: one that failed alone before, and one
 * that came after it then.
 *
 * @param struct stress_run *run
 *   The run.
 */
static void play_double_failures(struct stress_run *run) {
  const struct allocator_number_list *later_counts = &run->lists.later_counts;
  size_t pair_count = 0;
  for (size_t i = 0; i < later_counts->count; i++) {
    pair_count += later_counts->numbers[i];
  }
  size_t taken_count = take_rounds(run, pair_count);

  // All pairs stand in one row, and those with the same first request together.
  size_t group = 0;
  size_t group_start = 0;
  for (size_t i = 0; i < taken_count; i++) {
    size_t pair = pick_round(pair_count, taken_count, i);
    while (pair - group_start >= later_counts->numbers[group]) {
      group_start += later_counts->numbers[group];
      group++;
    }
    size_t first = pick_round(run->report.request_count, later_counts->count, group) + 1;
    play_round(run, ALLOCATOR_ROUND_TWO, first, first + 1 + pair - group_start);
  }
}

/**
 * Play the rounds in which requests fail at random.
 *
 * @param struct stress_run *run
 *   The run.
 */
static void play_random_failures(struct stress_run *run) {
  size_t chance = 2;
  for (size_t i = 0; i < RANDOM_ROUNDS; i++) {
    play_round(run, ALLOCATOR_ROUND_RANDOM, run->seed + i, chance);
    if (chance < run->report.request_count) {
      chance *= 2;
    } else {
      chance = 2;
    }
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
static void play_limits(struct stress_run *run, enum allocator_round_kind kind, const struct allocator_number_list *list) {
  size_t taken_count = take_rounds(run, list->count);
  for (size_t i = 0; i < taken_count; i++) {
    size_t place = list->count - 1 - pick_round(list->count, taken_count, i);
    play_round(run, kind, list->numbers[place] - 1, 0);
  }
}

/**
 * Play each kind of round.
 *
 * @param struct stress_run *run
 *   The run.
 * @param int is_strict
 *   1 when the blocks come from the strict allocator; otherwise 0.
 */
static void play_half(struct stress_run *run, int is_strict) {
  run->is_strict = is_strict;
  play_without_failure(run);
  if (run->is_over == 0) {
    play_single_failures(run);
  }
  if (run->is_over == 1) {
    return;
  }
  play_lasting_failures(run);
  play_double_failures(run);
  play_random_failures(run);
  play_limits(run, ALLOCATOR_ROUND_TOTAL, &run->lists.peaks);
  play_limits(run, ALLOCATOR_ROUND_BLOCK, &run->lists.sizes);
}

/** {@inheritdoc} */
struct allocator_stress_report allocator_stress_run(struct allocator_stress *stress, allocator_job job, void *context, size_t most_rounds, size_t seed) {
  struct stress_run run = {.stress = stress, .job = job, .context = context, .most_rounds = most_rounds, .seed = seed};
  run.report = empty_report();
  if (stress == NULL || job == NULL) {
    run.report.problem = ALLOCATOR_STRESS_NOT_RUN;
    return run.report;
  }
  allocator_number_list_start(&run.lists.sizes);
  allocator_number_list_start(&run.lists.peaks);
  allocator_number_list_start(&run.lists.later_counts);
  play_half(&run, 0);
  if (run.is_over == 0) {
    play_half(&run, 1);
  }
  allocator_number_list_free(&run.lists.sizes, &stress->source);
  allocator_number_list_free(&run.lists.peaks, &stress->source);
  allocator_number_list_free(&run.lists.later_counts, &stress->source);
  return run.report;
}

/** {@inheritdoc} */
struct allocator_stress_report allocator_stress_repeat(struct allocator_stress *stress, allocator_job job, void *context, const struct allocator_round *round) {
  struct allocator_stress_report report = empty_report();
  int is_missing = stress == NULL || job == NULL || round == NULL;
  if (is_missing || (round->kind == ALLOCATOR_ROUND_RANDOM && round->second == 0)) {
    report.problem = ALLOCATOR_STRESS_NOT_RUN;
    return report;
  }
  enum allocator_job_result result = allocator_stress_play(stress, round, job, context);
  enum allocator_stress_problem problem = allocator_stress_judge(stress, result);
  note_problem(&report, stress, problem);
  report.round = *round;
  report.request_number = stress->first_failed;
  report.request_count = stress->request_count - stress->requests_before;
  report.peak = stress->peak;
  report.round_count = 1;
  if (result == ALLOCATOR_JOB_DONE && stress->first_failed > 0) {
    report.done_count = 1;
  }
  return report;
}
