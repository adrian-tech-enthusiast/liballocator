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
 * @file allocator_stress.h
 * @brief Runs a job of a program under every way that memory can fail.
 *
 * malloc() almost never fails, so what a program does then is rarely tested, and
 * most tests make one request fail at a time. This allocator stands before another
 * one, its source. It runs a job again and again, and each time something else goes
 * wrong. After each round it looks for a wrong result, a block that is left, and a
 * mistake with memory. The report names the round and the request, so that this one
 * round can run again alone.
 *
 * The rounds, each of them without and with the strict allocator of
 * allocator_strict.h:
 *
 * - nothing fails;
 * - one request fails, each one in its turn;
 * - one request fails, and all after it;
 * - two requests fail, for each pair that can happen: when request 3 fails and the
 *   job then stops at request 5, the pairs are 3 with 4 and 3 with 5;
 * - requests fail at random, 100 rounds with the chances 1 in 2, 4, 8 and so on up to
 *   the number of requests;
 * - the total is limited to one byte less than each new peak of the job;
 * - a block is limited to one byte less than each size that the job asks for. Every
 *   other limit makes the same requests fail as one of these two kinds.
 *
 * The job runs on one thread, and does the same each time. No other thread may use
 * the stress allocator during a run. Outside of a run, it hands each request to its
 * source, and several threads may use it.
 *
 * What NULL and SIZE_MAX mean stands in allocator_type.h, for all headers.
 *
 * @see https://www.sqlite.org/testing.html
 *   "How SQLite Is Tested", section 3.1, "Out-Of-Memory Testing". The rounds in which
 *   one request fails, and in which all after it fail too, are from there. The pairs,
 *   the random rounds, the limits and the strict allocator are not.
 * @see https://doi.org/10.1145/2660193.2660195
 *   Guy L. Steele Jr., Doug Lea and Christine H. Flood, "Fast splittable pseudorandom
 *   number generators", 2014. The random rounds use its generator, SplitMix64.
 * @see https://prng.di.unimi.it/splitmix.c
 *   Sebastiano Vigna, the reference code of SplitMix64, 2015.
 */

#ifndef ALLOCATOR_STRESS_H
#define ALLOCATOR_STRESS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "allocator_block_table.h"
#include "allocator_job.h"
#include "allocator_status_codes.h"
#include "allocator_strict.h"
#include "allocator_type.h"

/**
 * What fails in a round.
 */
enum allocator_round_kind {

  /**
   * Nothing.
   */
  ALLOCATOR_ROUND_NONE = 0,

  /**
   * One request, with the number first.
   */
  ALLOCATOR_ROUND_ONE = 1,

  /**
   * The request with the number first, and all after it.
   */
  ALLOCATOR_ROUND_ONE_AND_ALL = 2,

  /**
   * The two requests with the numbers first and second.
   */
  ALLOCATOR_ROUND_TWO = 3,

  /**
   * Each request with the chance 1 in second, from the start number first.
   */
  ALLOCATOR_ROUND_RANDOM = 4,

  /**
   * Each request that would take the bytes of the job above first. A block that
   * gets smaller is never refused.
   */
  ALLOCATOR_ROUND_TOTAL = 5,

  /**
   * Each request for a block of more than first bytes.
   */
  ALLOCATOR_ROUND_BLOCK = 6,
};

/**
 * One round.
 */
struct allocator_round {

  /**
   * What fails.
   *
   * @var enum allocator_round_kind kind.
   */
  enum allocator_round_kind kind;

  /**
   * The first number of its kind, or 0. Requests are counted from 1.
   *
   * @var size_t first.
   */
  size_t first;

  /**
   * The second number of its kind, or 0.
   *
   * @var size_t second.
   */
  size_t second;

  /**
   * True when the blocks come from the strict allocator.
   *
   * @var bool is_strict.
   */
  bool is_strict;
};

/**
 * What a round has shown.
 */
enum allocator_stress_problem {

  /**
   * Nothing wrong.
   */
  ALLOCATOR_STRESS_NO_PROBLEM = 0,

  /**
   * The rounds couldn't run, or not all of them:
   *
   * - an argument is NULL, or no round was asked for;
   * - the round can't be played: its kind doesn't exist, it names the request 0 or one
   *   request twice, or it has the chance 1 in 0;
   * - the job never asked this allocator for memory;
   * - the source had too little memory for the job, although nothing was made to
   *   fail, or for the lists of the rounds.
   */
  ALLOCATOR_STRESS_NOT_RUN = 1,

  /**
   * The job said that its result is wrong.
   */
  ALLOCATOR_STRESS_WRONG_RESULT = 2,

  /**
   * The job said that there was no memory, and every request was given.
   */
  ALLOCATOR_STRESS_NO_REASON = 3,

  /**
   * The job didn't free all its blocks.
   */
  ALLOCATOR_STRESS_BLOCK_LEFT = 4,

  /**
   * The job made a mistake with memory. In a round without the strict allocator, it
   * is only one that can be seen there: an address that isn't in use was freed or
   * resized.
   */
  ALLOCATOR_STRESS_MISTAKE = 5,

  /**
   * The job doesn't do the same each time: it asked for other memory than before.
   */
  ALLOCATOR_STRESS_NOT_THE_SAME = 6,
};

/**
 * What a run has shown.
 */
struct allocator_stress_report {

  /**
   * The problem of the first round that has one. When a round has several, this is
   * the first of: a mistake, a block that is left, a wrong result, no reason, not the
   * same.
   *
   * @var enum allocator_stress_problem problem.
   */
  enum allocator_stress_problem problem;

  /**
   * That round, for allocator_stress_repeat().
   *
   * @var struct allocator_round round.
   */
  struct allocator_round round;

  /**
   * The first request that failed in it, counted from 1. 0: none failed.
   *
   * @var size_t request_number.
   */
  size_t request_number;

  /**
   * The first mistake of that round, or a block that is left. Its request is counted
   * from the start of the round. Without one, mistake is ALLOCATOR_NO_MISTAKE.
   *
   * @var struct allocator_finding finding.
   */
  struct allocator_finding finding;

  /**
   * The number of rounds with a problem. A run that couldn't start counts as one, so 0
   * always means that rounds were played, and nothing is wrong.
   *
   * @var size_t problem_count.
   */
  size_t problem_count;

  /**
   * How many requests the job makes when nothing fails.
   *
   * @var size_t request_count.
   */
  size_t request_count;

  /**
   * The most bytes that the job has in use when nothing fails.
   *
   * @var size_t peak.
   */
  size_t peak;

  /**
   * The number of rounds.
   *
   * @var size_t round_count.
   */
  size_t round_count;

  /**
   * At least how many rounds were left out, because there were more of a kind than the
   * caller wants. The pairs of a first request that was left out aren't known.
   *
   * @var size_t left_out_count.
   */
  size_t left_out_count;

  /**
   * How many rounds ended with ALLOCATOR_JOB_DONE although a request failed. That is
   * no problem when the job has a second way without that memory. When it has none, it
   * hides a failure.
   *
   * @var size_t done_count.
   */
  size_t done_count;
};

/**
 * What the first round writes down for the others. For the library only.
 */
struct allocator_stress_lists;

/**
 * A stress allocator. The program declares one, and it has to stay as long as the
 * program uses memory. Its fields are for the library only.
 */
struct allocator_stress {

  /**
   * Where the blocks come from.
   *
   * @var struct allocator source.
   */
  struct allocator source;

  /**
   * The start number of the first random round of a run.
   *
   * @var size_t seed.
   */
  size_t seed;

  /**
   * Stands before the source in every second half of a run. In each round it gets the
   * addresses that nobody knows, and tells what is wrong with them.
   *
   * @var struct allocator_strict strict.
   */
  struct allocator_strict strict;

  /**
   * Each block in use, with its size. Its lock guards the two fields below, too.
   *
   * @var struct allocator_block_table table.
   */
  struct allocator_block_table table;

  /**
   * The bytes in use.
   *
   * @var size_t bytes.
   */
  size_t bytes;

  /**
   * The requests since the start.
   *
   * @var size_t request_count.
   */
  size_t request_count;

  /**
   * True during a round.
   *
   * @var bool is_running.
   */
  bool is_running;

  /**
   * The round of now, or the last one. The fields below belong to it.
   *
   * @var struct allocator_round round.
   */
  struct allocator_round round;

  /**
   * The state of the generator in a random round.
   *
   * @var uint64_t random_state.
   */
  uint64_t random_state;

  /**
   * The bytes in use at its start.
   *
   * @var size_t bytes_before.
   */
  size_t bytes_before;

  /**
   * The requests before its start.
   *
   * @var size_t requests_before.
   */
  size_t requests_before;

  /**
   * The most bytes in use, without those from before its start.
   *
   * @var size_t peak.
   */
  size_t peak;

  /**
   * The first request that failed because the round wants it, or 0.
   *
   * @var size_t first_chosen.
   */
  size_t first_chosen;

  /**
   * How many requests failed because the round wants it.
   *
   * @var size_t chosen_count.
   */
  size_t chosen_count;

  /**
   * The first request that failed for any reason, or 0.
   *
   * @var size_t first_failed.
   */
  size_t first_failed;

  /**
   * How many requests failed for any reason.
   *
   * @var size_t failed_count.
   */
  size_t failed_count;

  /**
   * The first mistake, or a block that is left.
   *
   * @var struct allocator_finding finding.
   */
  struct allocator_finding finding;

  /**
   * What the round writes down, or NULL.
   *
   * @var struct allocator_stress_lists *lists.
   */
  struct allocator_stress_lists *lists;
};

/**
 * Start a stress allocator, without a block.
 *
 * Start it once. After a second start it knows none of its blocks any more: the memory of
 * its table is lost, and each block from before is an unknown one.
 *
 * @param struct allocator_stress *stress
 *   The stress allocator.
 * @param const struct allocator *source
 *   Where the blocks come from, which is copied and was started before. NULL stands for
 *   malloc(). The stress allocator's own functions are refused: it would ask itself
 *   without end. So would two allocators that get each other's functions, and that isn't
 *   noticed.
 *
 * @return enum allocator_status
 *   ALLOCATOR_OK when it is started. ALLOCATOR_BAD_ARGUMENT when the stress allocator is NULL, when
 *   the source lacks a function or is the stress allocator itself, or when it is NULL in a build
 *   without malloc().
 */
enum allocator_status allocator_stress_start(struct allocator_stress *stress, const struct allocator *source);

/**
 * Start a stress allocator in front of malloc(), and set it as the allocator of the program. A
 * program does that once, before its first block, and can then run as many jobs as it likes.
 *
 * @param struct allocator_stress *stress
 *   The stress allocator.
 *
 * @return enum allocator_status
 *   ALLOCATOR_OK when every block of the program goes through it from now on. ALLOCATOR_TOO_LATE
 *   when an allocator is set or a block was asked for already. ALLOCATOR_BAD_ARGUMENT when the
 *   stress allocator is NULL, or in a build without malloc().
 */
enum allocator_status allocator_stress_install(struct allocator_stress *stress);

/**
 * Set the start number of the random rounds, for other ones than those of the last
 * run. Without this call, it is 1.
 *
 * @param struct allocator_stress *stress
 *   The stress allocator, which was started.
 * @param size_t seed
 *   The start number of the first random round. The next ones count up from there, so
 *   the same seed gives the same rounds.
 */
void allocator_stress_set_seed(struct allocator_stress *stress, size_t seed);

/**
 * Give a stress allocator as an allocator, for allocator_set() or as the source of another one.
 *
 * @param struct allocator_stress *stress
 *   The stress allocator, which was started.
 *
 * @return struct allocator
 *   The allocator.
 */
struct allocator allocator_stress_functions(struct allocator_stress *stress);

/**
 * Run a job under every way that memory can fail.
 *
 * The job runs once for each round. How many there are is known after the rounds with
 * one failure, and never more than 10 times most_rounds and 202: five kinds have
 * that many at most, and there are 100 random ones and one in which nothing fails,
 * all of them without and with the strict allocator.
 *
 * @param struct allocator_stress *stress
 *   The stress allocator, which was started, and from which the job gets its memory.
 * @param size_t most_rounds
 *   The most rounds of each kind but the random ones. When a kind has more, they are
 *   taken evenly from all of them, the first and the last one included. The pairs then
 *   are those of the first failures that were taken. 0 is refused.
 * @param allocator_job_function job
 *   The job.
 * @param void *context
 *   Handed to it as it is.
 *
 * @return struct allocator_stress_report
 *   What it has shown. ALLOCATOR_STRESS_NO_PROBLEM in problem: nothing is wrong.
 */
struct allocator_stress_report allocator_stress_run(struct allocator_stress *stress, size_t most_rounds, allocator_job_function job, void *context);

/**
 * Run a job in one round alone, such as the one of a report. A debugger can stop at
 * the request that the report names.
 *
 * @param struct allocator_stress *stress
 *   The stress allocator, which was started, and from which the job gets its memory.
 * @param const struct allocator_round *round
 *   The round.
 * @param allocator_job_function job
 *   The job.
 * @param void *context
 *   Handed to it as it is.
 *
 * @return struct allocator_stress_report
 *   What it has shown. Its counts are those of this round. A request that the round
 *   names and that never comes is no problem here, and request_number is 0 then.
 */
struct allocator_stress_report allocator_stress_repeat(struct allocator_stress *stress, const struct allocator_round *round, allocator_job_function job, void *context);

#endif // ALLOCATOR_STRESS_H
