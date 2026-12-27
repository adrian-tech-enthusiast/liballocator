/**
 * @file stress_round.c
 * @brief The stress allocator: it refuses the requests that a round chooses, and writes
 * down what the job did.
 */

#include <string.h>
#include "../include/allocator_size.h"
#include "block_table.h"
#include "complete_allocator.h"
#include "stress_round.h"

/**
 * How many bytes of freed blocks the strict allocator keeps back in a round.
 */
#define KEPT_SIZE 1000000

/**
 * The start number of the random rounds, when the program sets none.
 */
#define FIRST_SEED 1

/**
 * Give the next number of SplitMix64.
 *
 * @param uint64_t *state
 *   The state of the generator, which changes.
 *
 * @return uint64_t
 *   The number.
 */
static uint64_t next_random(uint64_t *state) {
  *state += 0x9E3779B97F4A7C15U;
  uint64_t number = *state;
  number = (number ^ (number >> 30)) * 0xBF58476D1CE4E5B9U;
  number = (number ^ (number >> 27)) * 0x94D049BB133111EBU;
  return number ^ (number >> 31);
}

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
 * One request of the job.
 */
struct stress_request {

  /**
   * Its number since the start of the round, from 1.
   *
   * @var size_t number.
   */
  size_t number;

  /**
   * The size of the block until now in bytes; 0 for a new one.
   *
   * @var size_t old_size.
   */
  size_t old_size;

  /**
   * The size that it asks for in bytes.
   *
   * @var size_t size.
   */
  size_t size;
};

/**
 * Count a request. In a round, the strict allocator counts it with the same number.
 *
 * @param struct allocator_stress *stress
 *   The stress allocator.
 *
 * @return size_t
 *   Its number since the start of the round.
 */
static size_t allocator_stress_count_request(struct allocator_stress *stress) {
  allocator_block_table_lock(&stress->table);
  stress->request_count++;
  size_t number = stress->request_count - stress->requests_before;
  allocator_block_table_unlock(&stress->table);
  if (stress->is_running != 0) {
    stress->strict.request_count = number - 1;
  }
  return number;
}

/**
 * Draw whether a request of a round with random failures fails.
 *
 * @param struct allocator_stress *stress
 *   The stress allocator, whose generator goes on.
 *
 * @return int
 *   1 when it has to fail; otherwise 0.
 */
static int allocator_stress_draw_failure(struct allocator_stress *stress) {
  uint64_t random_number = next_random(&stress->random_state);
  return random_number % stress->round.second == 0;
}

/**
 * Tell whether a request takes the bytes of the job above the limit of its round.
 *
 * @param const struct allocator_stress *stress
 *   The stress allocator.
 * @param const struct stress_request *request
 *   The request.
 *
 * @return int
 *   1 when it does; otherwise 0, and always for a block that doesn't grow.
 */
static int allocator_stress_is_above_total(const struct allocator_stress *stress, const struct stress_request *request) {
  if (request->size <= request->old_size) {
    return 0;
  }

  // No request passes the limit, so the bytes in use are never above it.
  size_t limit = allocator_size_add(stress->bytes_before, stress->round.first);
  size_t added_size = request->size - request->old_size;
  return added_size > limit - stress->bytes;
}

/**
 * Decide by the kind of the round whether a request has to fail.
 *
 * @param struct allocator_stress *stress
 *   The stress allocator, in a round.
 * @param const struct stress_request *request
 *   The request.
 *
 * @return int
 *   1 when it has to fail; otherwise 0.
 */
static int allocator_stress_follow_round(struct allocator_stress *stress, const struct stress_request *request) {
  const struct allocator_round *round = &stress->round;
  switch (round->kind) {
    case ALLOCATOR_ROUND_ONE:
      return request->number == round->first;
    case ALLOCATOR_ROUND_ONE_AND_ALL:
      return request->number >= round->first;
    case ALLOCATOR_ROUND_TWO:
      return request->number == round->first || request->number == round->second;
    case ALLOCATOR_ROUND_RANDOM:
      return allocator_stress_draw_failure(stress);
    case ALLOCATOR_ROUND_TOTAL:
      return allocator_stress_is_above_total(stress, request);
    case ALLOCATOR_ROUND_BLOCK:
      return request->size > round->first;
    case ALLOCATOR_ROUND_NONE:
    default:
      return 0;
  }
}

/**
 * Decide whether a request has to fail, and count it as chosen then. Outside of a round,
 * none has to.
 *
 * @param struct allocator_stress *stress
 *   The stress allocator.
 * @param const struct stress_request *request
 *   The request.
 *
 * @return int
 *   1 when it has to fail; otherwise 0.
 */
static int allocator_stress_choose_request(struct allocator_stress *stress, const struct stress_request *request) {
  if (stress->is_running == 0) {
    return 0;
  }
  int has_to_fail = allocator_stress_follow_round(stress, request);
  if (has_to_fail == 0) {
    return 0;
  }
  stress->chosen_count++;
  if (stress->first_chosen == 0) {
    stress->first_chosen = request->number;
  }
  return 1;
}

/**
 * Count a request that got no block.
 *
 * @param struct allocator_stress *stress
 *   The stress allocator, in a round.
 * @param size_t number
 *   The number of the request.
 */
static void allocator_stress_note_failure(struct allocator_stress *stress, size_t number) {
  stress->failed_count++;
  if (stress->first_failed == 0) {
    stress->first_failed = number;
  }
}

/**
 * Raise the peak of the round, when the job has more bytes in use now.
 *
 * @param struct allocator_stress *stress
 *   The stress allocator, in a round.
 */
static void allocator_stress_raise_peak(struct allocator_stress *stress) {
  // The job may have freed blocks from before the round.
  if (stress->bytes <= stress->bytes_before) {
    return;
  }
  size_t bytes_of_round = stress->bytes - stress->bytes_before;
  if (bytes_of_round > stress->peak) {
    stress->peak = bytes_of_round;
  }
}

/**
 * Write the size of a request into the lists for later rounds, and the peak when it is a
 * new one.
 *
 * @param struct allocator_stress *stress
 *   The stress allocator, in a round.
 * @param size_t size
 *   The size in bytes.
 * @param size_t old_peak
 *   The peak before the request.
 */
static void allocator_stress_write_lists(struct allocator_stress *stress, size_t size, size_t old_peak) {
  struct allocator_stress_lists *lists = stress->lists;
  int status = allocator_number_list_insert(&lists->sizes, size, &stress->source);
  if (status == 0 && stress->peak > old_peak) {
    status = allocator_number_list_add(&lists->peaks, stress->peak, &stress->source);
  }
  if (status != 0) {
    lists->is_incomplete = 1;
  }
}

/**
 * Write down what a request did, for the end of the round and for later rounds.
 * Outside of a round, nothing is written down.
 *
 * @param struct allocator_stress *stress
 *   The stress allocator.
 * @param const struct stress_request *request
 *   The request.
 * @param const void *block
 *   The block that it got, or NULL.
 */
static void allocator_stress_note_request(struct allocator_stress *stress, const struct stress_request *request, const void *block) {
  if (stress->is_running == 0) {
    return;
  }
  if (block == NULL) {
    allocator_stress_note_failure(stress, request->number);
  }
  size_t old_peak = stress->peak;
  allocator_stress_raise_peak(stress);
  if (stress->lists != NULL) {
    allocator_stress_write_lists(stress, request->size, old_peak);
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
static struct allocator allocator_stress_owner_of_new_blocks(struct allocator_stress *stress) {
  if (stress->is_running != 0 && stress->round.is_strict != 0) {
    return allocator_strict_functions(&stress->strict);
  }
  return stress->source;
}

/**
 * Tell whether a block came from the strict allocator.
 *
 * @param struct allocator_stress *stress
 *   The stress allocator.
 * @param const void *block
 *   The block.
 *
 * @return int
 *   1 when it did; otherwise 0.
 */
static int allocator_stress_is_strict_block(struct allocator_stress *stress, const void *block) {
  allocator_block_table_lock(&stress->strict.table);
  const struct allocator_block_record *found = allocator_block_table_find(&stress->strict.table, block);
  allocator_block_table_unlock(&stress->strict.table);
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
static struct allocator allocator_stress_find_owner(struct allocator_stress *stress, const void *block, const struct allocator_block_record *record) {
  int is_mistake = record->block == NULL && stress->is_running != 0;
  if (is_mistake || allocator_stress_is_strict_block(stress, block)) {
    return allocator_strict_functions(&stress->strict);
  }
  return stress->source;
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
static void allocator_stress_record_block(struct allocator_stress *stress, void *block, size_t size) {
  allocator_block_table_lock(&stress->table);
  struct allocator_block_record record = {.block = block, .size = size, .request_number = stress->request_count};
  allocator_block_table_put(&stress->table, &record);
  stress->bytes += size;
  allocator_block_table_unlock(&stress->table);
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
static void *allocator_stress_get_block(struct allocator_stress *stress, const struct stress_request *request) {
  int has_to_fail = allocator_stress_choose_request(stress, request);
  if (has_to_fail != 0) {
    return NULL;
  }
  struct allocator owner = allocator_stress_owner_of_new_blocks(stress);
  void *block = allocator_block_table_get_block(&stress->table, &stress->source, &owner, request->size);
  if (block != NULL) {
    allocator_stress_record_block(stress, block, request->size);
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
static void *allocate_under_stress(size_t size, void *context) {
  struct allocator_stress *stress = context;
  size_t number = allocator_stress_count_request(stress);
  struct stress_request request = {.number = number, .old_size = 0, .size = size};
  void *block = allocator_stress_get_block(stress, &request);
  allocator_stress_note_request(stress, &request, block);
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
static void allocator_stress_change_record(struct allocator_stress *stress, struct allocator_block_record *record, void *new_block, size_t size) {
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
static void allocator_stress_put_back(struct allocator_stress *stress, struct allocator_block_record *record, void *new_block, size_t size) {
  allocator_block_table_lock(&stress->table);
  if (new_block != NULL) {
    allocator_stress_change_record(stress, record, new_block, size);
  }
  allocator_block_table_put(&stress->table, record);
  allocator_block_table_unlock(&stress->table);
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
static void *resize_under_stress(void *block, size_t size, void *context) {
  struct allocator_stress *stress = context;
  size_t number = allocator_stress_count_request(stress);
  struct allocator_block_record record = allocator_block_table_remove(&stress->table, block);
  struct stress_request request = {.number = number, .old_size = record.size, .size = size};
  int has_to_fail = allocator_stress_choose_request(stress, &request);
  void *new_block = NULL;
  if (has_to_fail == 0) {
    struct allocator owner = allocator_stress_find_owner(stress, block, &record);
    new_block = owner.resize(block, size, owner.context);
  }
  if (record.block != NULL) {
    allocator_stress_put_back(stress, &record, new_block, size);
  }
  allocator_stress_note_request(stress, &request, new_block);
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
  struct allocator_block_record record = allocator_block_table_remove(&stress->table, block);
  struct allocator owner = allocator_stress_find_owner(stress, block, &record);
  owner.release(block, owner.context);
  if (record.block == NULL) {
    return;
  }
  allocator_block_table_lock(&stress->table);
  stress->bytes -= record.size;
  allocator_block_table_unlock(&stress->table);
  allocator_block_table_give_back(&stress->table, &stress->source);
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
static const struct allocator_block_record *allocator_stress_first_left_block(const struct allocator_stress *stress) {
  const struct allocator_block_record *first = NULL;
  size_t first_number = SIZE_MAX;
  for (size_t i = 0; i < stress->table.capacity; i++) {
    const struct allocator_block_record *record = &stress->table.records[i];
    int is_of_round = record->block != NULL && record->request_number > stress->requests_before;
    if (is_of_round != 0 && record->request_number < first_number) {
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
static void allocator_stress_look_for_left_block(struct allocator_stress *stress) {
  if (stress->finding.mistake != ALLOCATOR_NO_MISTAKE) {
    return;
  }
  const struct allocator_block_record *left = allocator_stress_first_left_block(stress);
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
static void allocator_stress_begin_round(struct allocator_stress *stress, const struct allocator_round *round) {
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
  stress->is_running = 1;
}

/**
 * End a round, and look for what the job left behind.
 *
 * @param struct allocator_stress *stress
 *   The stress allocator.
 */
static void allocator_stress_end_round(struct allocator_stress *stress) {
  stress->is_running = 0;

  // Its return is a count; what the round is judged by is the finding it reports, in stress->finding.
  (void)allocator_strict_finish(&stress->strict);
  allocator_stress_look_for_left_block(stress);
}

/** {@inheritdoc} */
int allocator_stress_start(struct allocator_stress *stress, const struct allocator *source) {
  struct allocator own_functions = allocator_stress_functions(stress);
  const struct allocator *checked_source = allocator_source_or_default(source, &own_functions);
  if (stress == NULL || checked_source == NULL) {
    return 1;
  }
  memset(stress, 0, sizeof(*stress));
  stress->source = *checked_source;
  stress->seed = FIRST_SEED;
  allocator_block_table_start(&stress->table);
  int status = allocator_strict_start(&stress->strict, checked_source, KEPT_SIZE);
  allocator_strict_set_report(&stress->strict, remember_finding, stress);
  return status;
}

/** {@inheritdoc} */
void allocator_stress_set_seed(struct allocator_stress *stress, size_t seed) {
  if (stress == NULL) {
    return;
  }
  stress->seed = seed;
}

/** {@inheritdoc} */
struct allocator allocator_stress_functions(struct allocator_stress *stress) {
  if (stress == NULL) {
    return allocator_without_functions();
  }
  struct allocator functions = {allocate_under_stress, resize_under_stress, free_under_stress, stress};
  return functions;
}

/** {@inheritdoc} */
enum allocator_job_result allocator_stress_play(struct allocator_stress *stress, const struct allocator_round *round, allocator_job job, void *context) {
  allocator_stress_begin_round(stress, round);
  enum allocator_job_result result = job(context);
  allocator_stress_end_round(stress);
  return result;
}

/** {@inheritdoc} */
enum allocator_stress_problem allocator_stress_judge(const struct allocator_stress *stress, enum allocator_job_result result) {
  if (stress->finding.mistake == ALLOCATOR_BLOCK_LEFT) {
    return ALLOCATOR_STRESS_BLOCK_LEFT;
  }
  if (stress->finding.mistake != ALLOCATOR_NO_MISTAKE) {
    return ALLOCATOR_STRESS_MISTAKE;
  }
  if (result == ALLOCATOR_JOB_FAILED && stress->first_failed == 0) {
    return ALLOCATOR_STRESS_NO_REASON;
  }
  if (result == ALLOCATOR_JOB_DONE || result == ALLOCATOR_JOB_FAILED) {
    return ALLOCATOR_STRESS_NO_PROBLEM;
  }
  return ALLOCATOR_STRESS_WRONG_RESULT;
}
