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
 * @file allocator_stress_round.c
 * @brief One round of a job. The stress allocator hands each request on to its source, or to a
 *   strict allocator, and knows every block, so it finds what the job leaves behind.
 *   allocator_stress_requests.c decides which request fails.
 */

#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "../include/allocator.h"
#include "../include/allocator_stress.h"
#include "allocator_stress_requests.h"
#include "allocator_stress_round.h"
#include "block_table.h"
#include "chosen_source.h"
#include "complete_allocator.h"

/**
 * How many bytes of freed blocks the strict allocator keeps back in a round.
 */
#define KEPT_SIZE 1000000

/**
 * The start number of the random rounds, when the program sets none.
 */
#define FIRST_SEED 1

/**
 * Remember the first mistake of a round.
 *
 * @param const struct allocator_finding *finding
 *   What the strict allocator found.
 * @param void *context
 *   The struct allocator_stress.
 */
static void remember_finding(const struct allocator_finding *finding, void *context) {
  struct allocator_stress *stress = context;

  // A block that is left is no mistake yet: it may be from an earlier round.
  if (finding->mistake != ALLOCATOR_BLOCK_LEFT && stress->finding.mistake == ALLOCATOR_NO_MISTAKE) {
    stress->finding = *finding;
  }
}

/**
 * Give the allocator that new blocks come from.
 *
 * @param struct allocator_stress *stress
 *   The stress allocator.
 *
 * @return struct allocator
 *   The strict allocator in a round that wants it; otherwise the source.
 */
static struct allocator owner_of_new_blocks(struct allocator_stress *stress) {
  if (stress->is_running && stress->round.is_strict) {
    return allocator_strict_functions(&stress->strict);
  }
  return stress->source;
}

/**
 * Tell whether a block came from the strict allocator.
 *
 * @param const struct allocator_stress *stress
 *   The stress allocator. The caller has the lock of the strict one's table.
 * @param const void *block
 *   The block.
 *
 * @return bool
 *   True when it did.
 */
static bool is_from_strict_allocator(const struct allocator_stress *stress, const void *block) {
  const struct allocator_block_record *found = allocator_internal_block_table_find(&stress->strict.table, block);
  return found != NULL;
}

/**
 * Give the allocator that has to resize or free a block.
 *
 * @param struct allocator_stress *stress
 *   The stress allocator.
 * @param const void *block
 *   The block.
 * @param const struct allocator_block_record *record
 *   What the table of the stress allocator had about it. Its block is NULL when that was
 *   nothing.
 *
 * @return struct allocator
 *   The strict allocator when it has the block, and during a round for an address that
 *   nobody knows: it tells the mistake, and doesn't touch what is there. Otherwise the
 *   source.
 */
static struct allocator find_owner(struct allocator_stress *stress, const void *block, const struct allocator_block_record *record) {
  if (record->block == NULL && stress->is_running) {
    return allocator_strict_functions(&stress->strict);
  }
  allocator_internal_block_table_lock(&stress->strict.table);
  bool is_strict_block = is_from_strict_allocator(stress, block);
  allocator_internal_block_table_unlock(&stress->strict.table);
  return is_strict_block ? allocator_strict_functions(&stress->strict) : stress->source;
}

/**
 * Write a new block down.
 *
 * @param struct allocator_stress *stress
 *   The stress allocator.
 * @param void *block
 *   The block, whose place in the table is reserved.
 * @param size_t size
 *   The size in bytes.
 */
static void record_block(struct allocator_stress *stress, void *block, size_t size) {
  allocator_internal_block_table_lock(&stress->table);
  struct allocator_block_record record = {.block = block, .size = size, .request_number = stress->request_count};
  allocator_internal_block_table_put(&stress->table, &record);
  stress->bytes += size;
  allocator_internal_block_table_unlock(&stress->table);
}

/**
 * Get a new block, unless the round wants the request to fail.
 *
 * @param struct allocator_stress *stress
 *   The stress allocator.
 * @param const struct stress_request *request
 *   The request.
 *
 * @return void*
 *   The block, or NULL.
 */
static void* get_block(struct allocator_stress *stress, const struct stress_request *request) {
  bool has_to_fail = allocator_internal_stress_choose_request(stress, request);
  if (has_to_fail) {
    return NULL;
  }
  struct allocator owner = owner_of_new_blocks(stress);
  void *block = allocator_internal_block_table_get_block(&stress->table, &stress->source, &owner, request->size);
  if (block != NULL) {
    record_block(stress, block, request->size);
  }
  return block;
}

/**
 * Allocate a block, unless the round wants the request to fail.
 *
 * @param size_t size
 *   The size in bytes.
 * @param void *context
 *   The struct allocator_stress.
 *
 * @return void*
 *   The block, or NULL.
 */
static void* allocate_under_stress(size_t size, void *context) {
  struct allocator_stress *stress = context;
  size_t number = allocator_internal_stress_count_request(stress);
  struct stress_request request = {.number = number, .old_size = 0, .size = size};
  void *block = get_block(stress, &request);
  allocator_internal_stress_note_request(stress, &request, block);
  return block;
}

/**
 * Change a record to the block that a resize gave. The caller has the lock.
 *
 * @param struct allocator_stress *stress
 *   The stress allocator.
 * @param struct allocator_block_record *record
 *   The record.
 * @param void *new_block
 *   The new block.
 * @param size_t size
 *   Its size in bytes.
 */
static void change_record(struct allocator_stress *stress, struct allocator_block_record *record, void *new_block, size_t size) {
  stress->bytes = stress->bytes - record->size + size;
  record->block = new_block;
  record->size = size;

  // A block from before the round isn't one that the job has to free.
  if (record->request_number > stress->requests_before) {
    record->request_number = stress->request_count;
  }
}

/**
 * Put a record back that was taken out for a resize.
 *
 * @param struct allocator_stress *stress
 *   The stress allocator.
 * @param struct allocator_block_record *record
 *   The record.
 * @param void *new_block
 *   The new block, or NULL when the old one is as it was.
 * @param size_t size
 *   The size of the new block in bytes.
 */
static void put_back(struct allocator_stress *stress, struct allocator_block_record *record, void *new_block, size_t size) {
  allocator_internal_block_table_lock(&stress->table);
  if (new_block != NULL) {
    change_record(stress, record, new_block, size);
  }
  allocator_internal_block_table_put(&stress->table, record);
  allocator_internal_block_table_unlock(&stress->table);
}

/**
 * Give a block another size, unless the round wants the request to fail.
 *
 * @param void *block
 *   The block.
 * @param size_t size
 *   The new size in bytes.
 * @param void *context
 *   The struct allocator_stress.
 *
 * @return void*
 *   The block, or NULL, and then the old one is as it was.
 */
static void* resize_under_stress(void *block, size_t size, void *context) {
  struct allocator_stress *stress = context;
  size_t number = allocator_internal_stress_count_request(stress);
  struct allocator_block_record record = allocator_internal_block_table_remove(&stress->table, block);
  struct stress_request request = {.number = number, .old_size = record.size, .size = size};
  bool has_to_fail = allocator_internal_stress_choose_request(stress, &request);
  void *new_block = NULL;
  if (!has_to_fail) {
    struct allocator owner = find_owner(stress, block, &record);
    new_block = owner.resize(block, size, owner.context);
  }
  if (record.block != NULL) {
    put_back(stress, &record, new_block, size);
  }
  allocator_internal_stress_note_request(stress, &request, new_block);
  return new_block;
}

/**
 * Free a block.
 *
 * @param void *block
 *   The block.
 * @param void *context
 *   The struct allocator_stress.
 */
static void free_under_stress(void *block, void *context) {
  struct allocator_stress *stress = context;
  struct allocator_block_record record = allocator_internal_block_table_remove(&stress->table, block);
  struct allocator owner = find_owner(stress, block, &record);
  owner.release(block, owner.context);
  if (record.block == NULL) {
    return;
  }
  allocator_internal_block_table_lock(&stress->table);
  stress->bytes -= record.size;
  allocator_internal_block_table_unlock(&stress->table);
  allocator_internal_block_table_give_back(&stress->table, &stress->source);
}

/**
 * Find the first block of a round that is left.
 *
 * @param const struct allocator_stress *stress
 *   The stress allocator.
 *
 * @return const struct allocator_block_record*
 *   The record of the block that was asked for first; NULL when none is left.
 */
static const struct allocator_block_record* find_first_left_block(const struct allocator_stress *stress) {
  const struct allocator_block_record *first = NULL;
  size_t first_number = SIZE_MAX;
  for (size_t i = 0; i < stress->table.capacity; i++) {
    const struct allocator_block_record *record = &stress->table.records[i];
    bool is_of_round = record->block != NULL && record->request_number > stress->requests_before;
    if (is_of_round && record->request_number < first_number) {
      first_number = record->request_number;
      first = record;
    }
  }
  return first;
}

/**
 * Look for a block of the round that is left, unless there was a mistake.
 *
 * @param struct allocator_stress *stress
 *   The stress allocator. Its finding gets the first one.
 */
static void look_for_left_block(struct allocator_stress *stress) {
  if (stress->finding.mistake != ALLOCATOR_NO_MISTAKE) {
    return;
  }
  const struct allocator_block_record *left = find_first_left_block(stress);
  if (left == NULL) {
    return;
  }
  stress->finding.mistake = ALLOCATOR_BLOCK_LEFT;
  stress->finding.block = left->block;
  stress->finding.size = left->size;
  stress->finding.request_number = left->request_number - stress->requests_before;
}

/**
 * Start a round, with nothing counted.
 *
 * @param struct allocator_stress *stress
 *   The stress allocator.
 * @param const struct allocator_round *round
 *   What fails.
 */
static void begin_round(struct allocator_stress *stress, const struct allocator_round *round) {
  stress->round = *round;
  stress->random_state = round->first;
  stress->bytes_before = stress->bytes;
  stress->requests_before = stress->request_count;
  stress->peak = 0;
  stress->first_chosen = 0;
  stress->chosen_count = 0;
  stress->first_failed = 0;
  stress->failed_count = 0;
  stress->finding = (struct allocator_finding){.mistake = ALLOCATOR_NO_MISTAKE};
  stress->is_running = true;
}

/**
 * End a round, and look for what the job left behind.
 *
 * @param struct allocator_stress *stress
 *   The stress allocator.
 */
static void end_round(struct allocator_stress *stress) {
  stress->is_running = false;

  // Its return is a count; what the round is judged by is the finding it reports, in
  // stress->finding.
  (void)allocator_strict_finish(&stress->strict);
  look_for_left_block(stress);
}

/** {@inheritdoc} */
bool allocator_internal_is_started_stress(const struct allocator_stress *stress) {
  return stress != NULL && allocator_internal_is_complete(&stress->source);
}

/**
 * Put the functions of a stress allocator together. It doesn't have to be started.
 *
 * @param struct allocator_stress *stress
 *   The stress allocator.
 *
 * @return struct allocator
 *   The allocator.
 */
static struct allocator make_stress_functions(struct allocator_stress *stress) {
  struct allocator functions = {.allocate = allocate_under_stress, .resize = resize_under_stress, .release = free_under_stress, .context = stress};
  return functions;
}

/**
 * Choose where the blocks of a stress allocator come from.
 *
 * @param struct allocator_stress *stress
 *   The stress allocator that has to start.
 * @param const struct allocator *source
 *   The source that the caller wants, or NULL for malloc().
 *
 * @return const struct allocator*
 *   The source. NULL when the stress allocator can't start: it is NULL itself, the source
 *   lacks a function or is this allocator, or malloc() isn't in this build.
 */
static const struct allocator* choose_stress_source(struct allocator_stress *stress, const struct allocator *source) {
  if (stress == NULL) {
    return NULL;
  }
  struct allocator own_functions = make_stress_functions(stress);
  return allocator_internal_source_or_default(source, &own_functions);
}

/** {@inheritdoc} */
enum allocator_status allocator_stress_start(struct allocator_stress *stress, const struct allocator *source) {
  const struct allocator *chosen_source = choose_stress_source(stress, source);
  if (chosen_source == NULL) {
    return ALLOCATOR_BAD_ARGUMENT;
  }
  memset(stress, 0, sizeof(*stress));
  stress->source = *chosen_source;
  stress->seed = FIRST_SEED;
  allocator_internal_block_table_start(&stress->table);
  enum allocator_status status = allocator_strict_start(&stress->strict, KEPT_SIZE, chosen_source);
  allocator_strict_set_report(&stress->strict, remember_finding, stress);
  return status;
}

/** {@inheritdoc} */
enum allocator_status allocator_stress_install(struct allocator_stress *stress) {
  const struct allocator *source = choose_stress_source(stress, NULL);
  if (source == NULL) {
    return ALLOCATOR_BAD_ARGUMENT;
  }

  // The choice comes first: a stress allocator that is in use already keeps its table then.
  struct allocator functions = make_stress_functions(stress);
  enum allocator_status status = allocator_set(&functions);
  if (status != ALLOCATOR_OK) {
    return status;
  }
  return allocator_stress_start(stress, source);
}

/** {@inheritdoc} */
void allocator_stress_set_seed(struct allocator_stress *stress, size_t seed) {
  if (!allocator_internal_is_started_stress(stress)) {
    return;
  }
  stress->seed = seed;
}

/** {@inheritdoc} */
struct allocator allocator_stress_functions(struct allocator_stress *stress) {
  if (!allocator_internal_is_started_stress(stress)) {
    return allocator_internal_without_functions();
  }
  return make_stress_functions(stress);
}

/** {@inheritdoc} */
enum allocator_job_result allocator_internal_stress_play(struct allocator_stress *stress, const struct allocator_round *round, allocator_job_function job, void *context) {
  begin_round(stress, round);
  enum allocator_job_result result = job(context);
  end_round(stress);
  return result;
}
