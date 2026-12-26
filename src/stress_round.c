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
 * Count a request. In a round, the strict allocator counts it with the same number.
 *
 * @param struct allocator_stress *stress
 *   The stress allocator.
 *
 * @return size_t
 *   Its number since the start of the round.
 */
static size_t count_request(struct allocator_stress *stress) {
  allocator_block_table_lock(&stress->table);
  stress->request_count++;
  size_t number = stress->request_count - stress->requests_before;
  allocator_block_table_unlock(&stress->table);
  if (stress->is_running == 1) {
    stress->strict.request_count = number - 1;
  }
  return number;
}

/**
 * Tell whether a request takes the bytes of the job above the limit of its round.
 *
 * @param const struct allocator_stress *stress
 *   The stress allocator.
 * @param size_t old_size
 *   The size of the block in bytes, or 0 for a new one.
 * @param size_t size
 *   Its new size.
 *
 * @return int
 *   1 when it does; otherwise 0, and always for a block that doesn't grow.
 */
static int is_above_total(const struct allocator_stress *stress, size_t old_size, size_t size) {
  size_t limit = allocator_size_add(stress->bytes_before, stress->round.first);
  if (size <= old_size) {
    return 0;
  }

  // No request passes the limit, so the bytes in use are never above it.
  return size - old_size > limit - stress->bytes;
}

/**
 * Tell whether a request has to fail in this round.
 *
 * @param struct allocator_stress *stress
 *   The stress allocator.
 * @param size_t number
 *   The number of the request in this round.
 * @param size_t old_size
 *   The size of the block in bytes, or 0 for a new one.
 * @param size_t size
 *   Its new size.
 *
 * @return int
 *   1 when it has to fail; otherwise 0.
 */
static int is_chosen(struct allocator_stress *stress, size_t number, size_t old_size, size_t size) {
  const struct allocator_round *round = &stress->round;
  uint64_t random_number = 0;
  switch (round->kind) {
    case ALLOCATOR_ROUND_ONE:
      return number == round->first;
    case ALLOCATOR_ROUND_ONE_AND_ALL:
      return number >= round->first;
    case ALLOCATOR_ROUND_TWO:
      return number == round->first || number == round->second;
    case ALLOCATOR_ROUND_RANDOM:
      random_number = next_random(&stress->random_state);
      return random_number % round->second == 0;
    case ALLOCATOR_ROUND_TOTAL:
      return is_above_total(stress, old_size, size);
    case ALLOCATOR_ROUND_BLOCK:
      return size > round->first;
    case ALLOCATOR_ROUND_NONE:
    default:
      return 0;
  }
}

/**
 * Tell whether a request has to fail, and count it then. Outside of a round, none has
 * to.
 *
 * @param struct allocator_stress *stress
 *   The stress allocator.
 * @param size_t number
 *   The number of the request in this round.
 * @param size_t old_size
 *   The size of the block in bytes, or 0 for a new one.
 * @param size_t size
 *   Its new size.
 *
 * @return int
 *   1 when it has to fail; otherwise 0.
 */
static int choose_request(struct allocator_stress *stress, size_t number, size_t old_size, size_t size) {
  if (stress->is_running == 0) {
    return 0;
  }
  int has_to_fail = is_chosen(stress, number, old_size, size);
  if (has_to_fail == 1) {
    stress->chosen_count++;
  }
  if (has_to_fail == 1 && stress->first_chosen == 0) {
    stress->first_chosen = number;
  }
  return has_to_fail;
}

/**
 * Write down what a request did, for the end of the round and for later rounds.
 * Outside of a round, nothing is written down.
 *
 * @param struct allocator_stress *stress
 *   The stress allocator.
 * @param size_t number
 *   The number of the request in this round.
 * @param size_t size
 *   The size that it asked for, in bytes.
 * @param int is_given
 *   1 when it got its block; otherwise 0.
 */
static void note_request(struct allocator_stress *stress, size_t number, size_t size, int is_given) {
  if (stress->is_running == 0) {
    return;
  }
  if (is_given == 0) {
    stress->failed_count++;
  }
  if (is_given == 0 && stress->first_failed == 0) {
    stress->first_failed = number;
  }
  size_t old_peak = stress->peak;
  if (stress->bytes > stress->bytes_before && stress->bytes - stress->bytes_before > old_peak) {
    stress->peak = stress->bytes - stress->bytes_before;
  }
  struct allocator_stress_lists *lists = stress->lists;
  if (lists == NULL) {
    return;
  }
  int status = allocator_number_list_insert(&lists->sizes, size, &stress->source);
  if (status == 0 && stress->peak > old_peak) {
    status = allocator_number_list_add(&lists->peaks, stress->peak, &stress->source);
  }
  if (status != 0) {
    lists->is_incomplete = 1;
  }
}

/**
 * Give the allocator that a block came from.
 *
 * @param struct allocator_stress *stress
 *   The stress allocator.
 * @param const void *block
 *   The block.
 * @param int is_known
 *   1 when it is in the table of the stress allocator; otherwise 0.
 *
 * @return struct allocator
 *   The strict allocator when it has the block, and during a round for an address that
 *   nobody knows: it tells the mistake, and doesn't touch what is there. Otherwise the
 *   source.
 */
static struct allocator find_owner(struct allocator_stress *stress, const void *block, int is_known) {
  allocator_block_table_lock(&stress->strict.table);
  const struct allocator_block_record *found = allocator_block_table_find(&stress->strict.table, block);
  allocator_block_table_unlock(&stress->strict.table);
  int is_mistake = is_known == 0 && stress->is_running == 1;
  if (found != NULL || is_mistake) {
    return allocator_strict_functions(&stress->strict);
  }
  return stress->source;
}

/**
 * Take the record of a block out of the table. Its place stays reserved.
 *
 * @param struct allocator_stress *stress
 *   The stress allocator.
 * @param struct allocator_block_record *record
 *   Names the block, and gets its record. It stays as it is when there is none.
 *
 * @return int
 *   1 when there was a record; otherwise 0.
 */
static int take_record(struct allocator_stress *stress, struct allocator_block_record *record) {
  allocator_block_table_lock(&stress->table);
  struct allocator_block_record *found = allocator_block_table_find(&stress->table, record->block);
  int is_known = found != NULL;
  if (is_known == 1) {
    *record = allocator_block_table_take(&stress->table, found);
  }
  allocator_block_table_unlock(&stress->table);
  return is_known;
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
  size_t number = count_request(stress);
  int has_to_fail = choose_request(stress, number, 0, size);
  void *block = NULL;
  int reserve_status = 1;
  if (has_to_fail == 0) {
    reserve_status = allocator_block_table_reserve(&stress->table, &stress->source);
  }
  if (reserve_status == 0) {
    struct allocator owner = stress->source;
    if (stress->is_running == 1 && stress->round.is_strict == 1) {
      owner = allocator_strict_functions(&stress->strict);
    }
    block = owner.allocate(size, owner.context);
  }
  if (block != NULL) {
    allocator_block_table_lock(&stress->table);
    struct allocator_block_record record = {block, size, stress->request_count, 0, NULL};
    allocator_block_table_put(&stress->table, &record);
    stress->bytes += size;
    allocator_block_table_unlock(&stress->table);
  } else if (reserve_status == 0) {
    allocator_block_table_give_back(&stress->table, &stress->source);
  } else {
    // No place was reserved, so there is none to give back.
  }
  note_request(stress, number, size, block != NULL);
  return block;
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
  size_t number = count_request(stress);
  struct allocator_block_record record = {block, 0, 0, 0, NULL};
  int is_known = take_record(stress, &record);
  size_t old_size = record.size;
  int has_to_fail = choose_request(stress, number, old_size, size);
  void *new_block = NULL;
  if (has_to_fail == 0) {
    struct allocator owner = find_owner(stress, block, is_known);
    new_block = owner.resize(block, size, owner.context);
  }
  if (is_known == 1) {
    allocator_block_table_lock(&stress->table);
    if (new_block != NULL) {
      record.block = new_block;
      record.size = size;
      stress->bytes = stress->bytes - old_size + size;
    }

    // A block from before the round isn't one that the job has to free.
    if (new_block != NULL && record.request_number > stress->requests_before) {
      record.request_number = stress->request_count;
    }
    allocator_block_table_put(&stress->table, &record);
    allocator_block_table_unlock(&stress->table);
  }
  note_request(stress, number, size, new_block != NULL);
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
  struct allocator_block_record record = {block, 0, 0, 0, NULL};
  int is_known = take_record(stress, &record);
  struct allocator owner = find_owner(stress, block, is_known);
  owner.release(block, owner.context);
  if (is_known == 1) {
    allocator_block_table_lock(&stress->table);
    stress->bytes -= record.size;
    allocator_block_table_unlock(&stress->table);
    allocator_block_table_give_back(&stress->table, &stress->source);
  }
}

/**
 * Look for the first block of a round that is left.
 *
 * @param struct allocator_stress *stress
 *   The stress allocator. The finding gets the block, unless there was a mistake.
 */
static void find_left_block(struct allocator_stress *stress) {
  if (stress->finding.mistake != ALLOCATOR_NO_MISTAKE) {
    return;
  }
  size_t first_number = SIZE_MAX;
  for (size_t i = 0; i < stress->table.capacity; i++) {
    const struct allocator_block_record *record = &stress->table.records[i];
    int is_of_round = record->block != NULL && record->request_number > stress->requests_before;
    if (is_of_round == 1 && record->request_number < first_number) {
      first_number = record->request_number;
      stress->finding.mistake = ALLOCATOR_BLOCK_LEFT;
      stress->finding.block = record->block;
      stress->finding.size = record->size;
      stress->finding.request_number = record->request_number - stress->requests_before;
    }
  }
}

/** {@inheritdoc} */
int allocator_stress_start(struct allocator_stress *stress, const struct allocator *source) {
  const struct allocator *checked_source = allocator_source_or_default(source);
  if (stress == NULL || checked_source == NULL) {
    return 1;
  }
  memset(stress, 0, sizeof(*stress));
  stress->source = *checked_source;
  allocator_block_table_start(&stress->table);
  return allocator_strict_start(&stress->strict, checked_source, KEPT_SIZE, remember_finding, stress);
}

/** {@inheritdoc} */
struct allocator allocator_stress_functions(struct allocator_stress *stress) {
  struct allocator functions = {allocate_under_stress, resize_under_stress, free_under_stress, stress};
  return functions;
}

/** {@inheritdoc} */
enum allocator_job_result allocator_stress_play(struct allocator_stress *stress, const struct allocator_round *round, allocator_job job, void *context) {
  const struct allocator_finding no_finding = {ALLOCATOR_NO_MISTAKE, NULL, 0, 0};
  stress->round = *round;
  stress->random_state = round->first;
  stress->bytes_before = stress->bytes;
  stress->requests_before = stress->request_count;
  stress->peak = 0;
  stress->first_chosen = 0;
  stress->chosen_count = 0;
  stress->first_failed = 0;
  stress->failed_count = 0;
  stress->finding = no_finding;

  stress->is_running = 1;
  enum allocator_job_result result = job(context);
  stress->is_running = 0;

  // Its return is a count; what the round is judged by is the finding it reports, in stress->finding.
  (void)allocator_strict_finish(&stress->strict);
  find_left_block(stress);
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
