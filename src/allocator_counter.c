#include <stdint.h>
#include "../include/allocator_counter.h"
#include "block_table.h"
#include "complete_allocator.h"

/**
 * Count a call that asks for memory, and tell whether it has to fail: because of its
 * number, or because of the size of the block.
 *
 * @param struct allocator_counter *counter
 *   The counter.
 * @param size_t size
 *   The size of the block in bytes.
 *
 * @return int
 *   1 when it has to fail; otherwise 0.
 */
static int count_call(struct allocator_counter *counter, size_t size) {
  size_t call = atomic_fetch_add(&counter->call_count, 1) + 1;
  size_t first_failure = atomic_load(&counter->first_failure);
  size_t last_failure = atomic_load(&counter->last_failure);
  size_t block_limit = atomic_load(&counter->block_limit);
  int is_chosen = call >= first_failure && call <= last_failure;
  return is_chosen || size > block_limit;
}

/**
 * Claim bytes, when they are within the limit. They are claimed before the source is
 * asked, so two threads can't pass the limit together. The caller has the lock.
 *
 * @param struct allocator_counter *counter
 *   The counter.
 * @param size_t size
 *   The number of bytes.
 *
 * @return int
 *   1 when they are claimed; otherwise 0.
 */
static int claim_bytes(struct allocator_counter *counter, size_t size) {
  if (counter->claimed_bytes > counter->total_limit) {
    return 0;
  }
  if (size > counter->total_limit - counter->claimed_bytes) {
    return 0;
  }
  counter->claimed_bytes += size;
  return 1;
}

/**
 * Note that bytes are in use that were claimed before, and look whether that is a new
 * peak. The caller has the lock.
 *
 * @param struct allocator_counter *counter
 *   The counter.
 * @param size_t size
 *   The number of bytes.
 */
static void use_claimed_bytes(struct allocator_counter *counter, size_t size) {
  size_t bytes = atomic_load(&counter->bytes) + size;
  atomic_store(&counter->bytes, bytes);
  if (bytes > atomic_load(&counter->peak)) {
    atomic_store(&counter->peak, bytes);
  }
}

/**
 * Note that bytes are no longer in use. The caller has the lock.
 *
 * @param struct allocator_counter *counter
 *   The counter.
 * @param size_t size
 *   The number of bytes.
 */
static void give_up_bytes(struct allocator_counter *counter, size_t size) {
  size_t bytes = atomic_load(&counter->bytes) - size;
  atomic_store(&counter->bytes, bytes);
  counter->claimed_bytes -= size;
}

/**
 * Allocate a block, and measure it.
 *
 * @param struct allocator_counter *counter
 *   The counter, which measures.
 * @param size_t size
 *   The size in bytes.
 *
 * @return void*
 *   The source's block, or NULL.
 */
static void *allocate_and_measure(struct allocator_counter *counter, size_t size) {
  allocator_block_table_lock(&counter->table);
  int is_claimed = claim_bytes(counter, size);
  allocator_block_table_unlock(&counter->table);
  if (is_claimed == 0) {
    return NULL;
  }
  void *block = NULL;
  int reserve_status = allocator_block_table_reserve(&counter->table, &counter->source);
  if (reserve_status == 0) {
    block = counter->source.allocate(size, counter->source.context);
  }

  allocator_block_table_lock(&counter->table);
  if (block != NULL) {
    struct allocator_block_record record = {block, size, 0, 0, NULL};
    allocator_block_table_put(&counter->table, &record);
    use_claimed_bytes(counter, size);
  } else {
    counter->claimed_bytes -= size;
  }
  allocator_block_table_unlock(&counter->table);
  if (block == NULL && reserve_status == 0) {
    allocator_block_table_give_back(&counter->table, &counter->source);
  }
  return block;
}

/**
 * Give a block another size, and measure it.
 *
 * The record is taken out before the source is asked: as soon as the source has moved
 * the block, another thread can get the old address. The place of the record stays
 * reserved, so it can always be put back.
 *
 * @param struct allocator_counter *counter
 *   The counter, which measures.
 * @param void *block
 *   The block.
 * @param size_t size
 *   The new size in bytes.
 *
 * @return void*
 *   The source's block, or NULL, and then the old one is as it was.
 */
static void *resize_and_measure(struct allocator_counter *counter, void *block, size_t size) {
  allocator_block_table_lock(&counter->table);
  struct allocator_block_record *found = allocator_block_table_find(&counter->table, block);
  if (found == NULL) {
    allocator_block_table_unlock(&counter->table);
    return counter->source.resize(block, size, counter->source.context);
  }
  size_t added_size = 0;
  size_t removed_size = 0;
  if (size > found->size) {
    added_size = size - found->size;
  } else {
    removed_size = found->size - size;
  }

  // A block that doesn't grow is never refused, also above the limit.
  int is_claimed = added_size == 0 || claim_bytes(counter, added_size);
  if (is_claimed == 0) {
    allocator_block_table_unlock(&counter->table);
    return NULL;
  }
  struct allocator_block_record record = allocator_block_table_take(&counter->table, found);
  allocator_block_table_unlock(&counter->table);

  void *new_block = counter->source.resize(block, size, counter->source.context);

  allocator_block_table_lock(&counter->table);
  if (new_block != NULL) {
    use_claimed_bytes(counter, added_size);
    give_up_bytes(counter, removed_size);
    record.block = new_block;
    record.size = size;
  } else {
    counter->claimed_bytes -= added_size;
  }
  allocator_block_table_put(&counter->table, &record);
  allocator_block_table_unlock(&counter->table);
  return new_block;
}

/**
 * Free a block, and measure it no more.
 *
 * @param struct allocator_counter *counter
 *   The counter, which measures.
 * @param void *block
 *   The block.
 */
static void free_and_measure(struct allocator_counter *counter, void *block) {
  struct allocator_block_record record = {block, 0, 0, 0, NULL};
  allocator_block_table_lock(&counter->table);
  struct allocator_block_record *found = allocator_block_table_find(&counter->table, block);
  int is_known = found != NULL;
  if (is_known == 1) {
    record = allocator_block_table_take(&counter->table, found);
  }
  allocator_block_table_unlock(&counter->table);

  // The source has the bytes back first. Only then may another thread use them.
  counter->source.release(block, counter->source.context);
  if (is_known == 1) {
    allocator_block_table_lock(&counter->table);
    give_up_bytes(counter, record.size);
    allocator_block_table_unlock(&counter->table);
    allocator_block_table_give_back(&counter->table, &counter->source);
  }
}

/**
 * Allocate a block, and count it.
 *
 * @param size_t size
 *   The size in bytes.
 * @param void *context
 *   The counter.
 *
 * @return void*
 *   The source's block, or NULL.
 */
static void *allocate_and_count(size_t size, void *context) {
  struct allocator_counter *counter = context;
  int has_to_fail = count_call(counter, size);
  if (has_to_fail == 1) {
    return NULL;
  }
  void *block = NULL;
  if (counter->is_measuring == 1) {
    block = allocate_and_measure(counter, size);
  } else {
    block = counter->source.allocate(size, counter->source.context);
  }
  if (block != NULL) {
    atomic_fetch_add(&counter->block_count, 1);
  }
  return block;
}

/**
 * Give a block another size. It stays one block.
 *
 * @param void *block
 *   The block.
 * @param size_t size
 *   The new size in bytes.
 * @param void *context
 *   The counter.
 *
 * @return void*
 *   The source's block, or NULL, and then the old one is as it was.
 */
static void *resize_and_count(void *block, size_t size, void *context) {
  struct allocator_counter *counter = context;
  int has_to_fail = count_call(counter, size);
  if (has_to_fail == 1) {
    return NULL;
  }
  if (counter->is_measuring == 1) {
    return resize_and_measure(counter, block, size);
  }
  return counter->source.resize(block, size, counter->source.context);
}

/**
 * Free a block, and count it no more.
 *
 * @param void *block
 *   The block.
 * @param void *context
 *   The counter.
 */
static void free_and_count(void *block, void *context) {
  struct allocator_counter *counter = context;
  if (counter->is_measuring == 1) {
    free_and_measure(counter, block);
  } else {
    counter->source.release(block, counter->source.context);
  }
  atomic_fetch_sub(&counter->block_count, 1);
}

/** {@inheritdoc} */
int allocator_counter_start(struct allocator_counter *counter, const struct allocator *source) {
  const struct allocator *chosen_source = allocator_source_or_default(source);
  if (counter == NULL || chosen_source == NULL) {
    return 1;
  }
  counter->source = *chosen_source;
  atomic_init(&counter->block_count, 0);
  atomic_init(&counter->call_count, 0);
  atomic_init(&counter->first_failure, 0);
  atomic_init(&counter->last_failure, 0);
  atomic_init(&counter->block_limit, SIZE_MAX);
  counter->is_measuring = 0;
  allocator_block_table_start(&counter->table);
  counter->total_limit = SIZE_MAX;
  counter->claimed_bytes = 0;
  atomic_init(&counter->bytes, 0);
  atomic_init(&counter->peak, 0);
  return 0;
}

/** {@inheritdoc} */
int allocator_counter_start_measuring(struct allocator_counter *counter, const struct allocator *source) {
  int status = allocator_counter_start(counter, source);
  if (status == 0) {
    counter->is_measuring = 1;
  }
  return status;
}

/** {@inheritdoc} */
struct allocator allocator_counter_functions(struct allocator_counter *counter) {
  struct allocator functions = {allocate_and_count, resize_and_count, free_and_count, counter};
  return functions;
}

/** {@inheritdoc} */
size_t allocator_counter_blocks(const struct allocator_counter *counter) {
  return atomic_load(&counter->block_count);
}

/** {@inheritdoc} */
size_t allocator_counter_calls(const struct allocator_counter *counter) {
  return atomic_load(&counter->call_count);
}

/** {@inheritdoc} */
size_t allocator_counter_bytes(const struct allocator_counter *counter) {
  return atomic_load(&counter->bytes);
}

/** {@inheritdoc} */
size_t allocator_counter_peak(const struct allocator_counter *counter) {
  return atomic_load(&counter->peak);
}

/** {@inheritdoc} */
int allocator_counter_limit_total(struct allocator_counter *counter, size_t size) {
  if (counter->is_measuring == 0) {
    return 1;
  }
  allocator_block_table_lock(&counter->table);
  counter->total_limit = size;
  allocator_block_table_unlock(&counter->table);
  return 0;
}

/** {@inheritdoc} */
void allocator_counter_limit_block(struct allocator_counter *counter, size_t size) {
  atomic_store(&counter->block_limit, size);
}

/**
 * Make all calls between two numbers fail.
 *
 * @param struct allocator_counter *counter
 *   The counter.
 * @param size_t call_number
 *   The first one, counted from now on. 0, and a number that no program reaches,
 *   make no call fail.
 * @param int is_lasting
 *   1 when all later calls have to fail too; 0 for this one only.
 */
static void set_failures(struct allocator_counter *counter, size_t call_number, int is_lasting) {
  size_t call_count = atomic_load(&counter->call_count);
  if (call_number == 0 || call_number > SIZE_MAX - call_count) {
    allocator_counter_fail_none(counter);
    return;
  }
  size_t first_failure = call_count + call_number;
  size_t last_failure = first_failure;
  if (is_lasting == 1) {
    last_failure = SIZE_MAX;
  }
  atomic_store(&counter->first_failure, first_failure);
  atomic_store(&counter->last_failure, last_failure);
}

/** {@inheritdoc} */
void allocator_counter_fail_once(struct allocator_counter *counter, size_t call_number) {
  set_failures(counter, call_number, 0);
}

/** {@inheritdoc} */
void allocator_counter_fail_from(struct allocator_counter *counter, size_t call_number) {
  set_failures(counter, call_number, 1);
}

/**
 * Run one round of allocator_counter_fail_each(), and look how it ended.
 *
 * @param struct allocator_counter *counter
 *   The counter.
 * @param allocator_job job
 *   The job.
 * @param void *context
 *   What the job gets.
 * @param size_t round
 *   The round, which is also the request that has to fail.
 * @param int *has_failed
 *   Receives 1 when the job made that request; otherwise 0.
 *
 * @return int
 *   1 when the round ended as it must; otherwise 0.
 */
static int play_round(struct allocator_counter *counter, allocator_job job, void *context, size_t round, int *has_failed) {
  size_t calls_before = allocator_counter_calls(counter);
  size_t blocks_before = allocator_counter_blocks(counter);
  allocator_counter_fail_once(counter, round);
  enum allocator_job_result result = job(context);
  size_t call_count = allocator_counter_calls(counter) - calls_before;
  size_t blocks_after = allocator_counter_blocks(counter);
  enum allocator_job_result expected = ALLOCATOR_JOB_DONE;
  *has_failed = call_count >= round;
  if (*has_failed == 1) {
    expected = ALLOCATOR_JOB_FAILED;
  }
  return result == expected && blocks_after <= blocks_before;
}

/**
 * Note a round that ended in the wrong way.
 *
 * @param struct allocator_counter_report *report
 *   The report.
 * @param size_t round
 *   The round.
 */
static void note_wrong_round(struct allocator_counter_report *report, size_t round) {
  report->wrong_count++;
  if (report->first_wrong == 0) {
    report->first_wrong = round;
  }
}

/** {@inheritdoc} */
struct allocator_counter_report allocator_counter_fail_each(struct allocator_counter *counter, allocator_job job, void *context, size_t most_rounds) {
  struct allocator_counter_report report = {0, 0, 0};
  if (counter == NULL || job == NULL) {
    report.wrong_count = 1;
    return report;
  }
  size_t round = 1;
  int has_failed = 1;
  while (has_failed == 1 && round <= most_rounds) {
    int is_right = play_round(counter, job, context, round, &has_failed);
    if (is_right == 0) {
      note_wrong_round(&report, round);
    }
    if (has_failed == 1) {
      report.failed_count++;
      round++;
    }
  }
  allocator_counter_fail_none(counter);

  // The limit came first, so the job never had all its memory.
  if (has_failed == 1) {
    note_wrong_round(&report, round);
  }
  return report;
}

/** {@inheritdoc} */
void allocator_counter_fail_none(struct allocator_counter *counter) {
  atomic_store(&counter->last_failure, 0);
}
