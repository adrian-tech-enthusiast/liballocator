/**
 * @file allocator_counter.c
 * @brief An allocator that counts the blocks of another one, measures them, and refuses
 * the requests that a test chooses.
 */

#include <stdint.h>
#include "../include/allocator.h"
#include "../include/allocator_counter.h"
#include "../include/allocator_size.h"
#include "block_table.h"
#include "complete_allocator.h"

/**
 * Count a call that asks for memory.
 *
 * @param struct allocator_counter *counter
 *   The counter.
 *
 * @return size_t
 *   The number of the call, from 1.
 */
static size_t counter_count_call(struct allocator_counter *counter) {
  return atomic_fetch_add(&counter->call_count, 1) + 1;
}

/**
 * Tell whether a call has to fail: because of its number, or because of the size of
 * its block.
 *
 * @param const struct allocator_counter *counter
 *   The counter.
 * @param size_t call
 *   The number of the call.
 * @param size_t size
 *   The size of the block in bytes.
 *
 * @return int
 *   1 when it has to fail; otherwise 0.
 */
static int counter_has_to_refuse(const struct allocator_counter *counter, size_t call, size_t size) {
  size_t first_failure = atomic_load(&counter->first_failure);
  size_t last_failure = atomic_load(&counter->last_failure);
  size_t block_limit = atomic_load(&counter->block_limit);
  int is_chosen = call >= first_failure && call <= last_failure;
  return is_chosen || size > block_limit;
}

/**
 * Tell whether more bytes are within the limit. The caller has the lock.
 *
 * @param const struct allocator_counter *counter
 *   The counter.
 * @param size_t size
 *   The number of bytes.
 *
 * @return int
 *   1 when they are; otherwise 0. A limit that was set later can be below the bytes that
 *   are claimed already.
 */
static int counter_has_room(const struct allocator_counter *counter, size_t size) {
  if (counter->claimed_bytes > counter->total_limit) {
    return 0;
  }
  return size <= counter->total_limit - counter->claimed_bytes;
}

/**
 * Claim bytes, when they are within the limit. They are claimed before the source is
 * asked, so two threads can't pass the limit together.
 *
 * @param struct allocator_counter *counter
 *   The counter.
 * @param size_t size
 *   The number of bytes.
 *
 * @return int
 *   0 when they are claimed; 1 when they are above the limit.
 */
static int counter_claim(struct allocator_counter *counter, size_t size) {
  int status = 1;
  allocator_block_table_lock(&counter->table);
  if (counter_has_room(counter, size)) {
    counter->claimed_bytes += size;
    status = 0;
  }
  allocator_block_table_unlock(&counter->table);
  return status;
}

/**
 * Give claimed bytes up, because the source had none.
 *
 * @param struct allocator_counter *counter
 *   The counter.
 * @param size_t size
 *   The number of bytes.
 */
static void counter_give_up_claim(struct allocator_counter *counter, size_t size) {
  allocator_block_table_lock(&counter->table);
  counter->claimed_bytes -= size;
  allocator_block_table_unlock(&counter->table);
}

/**
 * Measure a block that has another size now. The bytes that it grows by were claimed
 * before. The caller has the lock.
 *
 * @param struct allocator_counter *counter
 *   The counter.
 * @param size_t old_size
 *   Its size until now in bytes; 0 for a new block.
 * @param size_t size
 *   Its new size; 0 for a block that is freed.
 */
static void counter_change_bytes(struct allocator_counter *counter, size_t old_size, size_t size) {
  size_t bytes = atomic_load(&counter->bytes) - old_size + size;
  atomic_store(&counter->bytes, bytes);
  if (bytes > atomic_load(&counter->peak)) {
    atomic_store(&counter->peak, bytes);
  }
  if (size < old_size) {
    counter->claimed_bytes -= old_size - size;
  }
}

/**
 * Write a new block down, and measure it.
 *
 * @param struct allocator_counter *counter
 *   The counter.
 * @param void *block
 *   The block. Its place in the table is reserved, and its bytes are claimed.
 * @param size_t size
 *   The size in bytes.
 */
static void counter_record_block(struct allocator_counter *counter, void *block, size_t size) {
  struct allocator_block_record record = {.block = block, .size = size};
  allocator_block_table_lock(&counter->table);
  allocator_block_table_put(&counter->table, &record);
  counter_change_bytes(counter, 0, size);
  allocator_block_table_unlock(&counter->table);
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
static void *counter_allocate_measured(struct allocator_counter *counter, size_t size) {
  int status = counter_claim(counter, size);
  if (status != 0) {
    return NULL;
  }
  void *block = allocator_block_table_get_block(&counter->table, &counter->source, &counter->source, size);
  if (block == NULL) {
    counter_give_up_claim(counter, size);
    return NULL;
  }
  counter_record_block(counter, block, size);
  return block;
}

/**
 * Let the source give a block another size, when the bytes that it grows by are within
 * the limit.
 *
 * @param struct allocator_counter *counter
 *   The counter, which measures.
 * @param const struct allocator_block_record *record
 *   The block.
 * @param size_t size
 *   The new size in bytes.
 *
 * @return void*
 *   The source's block, or NULL, and then the old one is as it was.
 */
static void *counter_resize_within_limit(struct allocator_counter *counter, const struct allocator_block_record *record, size_t size) {
  // A block that doesn't grow is never refused, also above the limit.
  if (size <= record->size) {
    return counter->source.resize(record->block, size, counter->source.context);
  }
  size_t added_size = size - record->size;
  int status = counter_claim(counter, added_size);
  if (status != 0) {
    return NULL;
  }
  void *new_block = counter->source.resize(record->block, size, counter->source.context);
  if (new_block == NULL) {
    counter_give_up_claim(counter, added_size);
  }
  return new_block;
}

/**
 * Put a record back that was taken out for a resize, and measure the block.
 *
 * @param struct allocator_counter *counter
 *   The counter.
 * @param struct allocator_block_record *record
 *   The record.
 * @param void *new_block
 *   The block that the source gave, or NULL when the old one is as it was.
 * @param size_t size
 *   The size of the new block in bytes.
 */
static void counter_put_back(struct allocator_counter *counter, struct allocator_block_record *record, void *new_block, size_t size) {
  allocator_block_table_lock(&counter->table);
  if (new_block != NULL) {
    counter_change_bytes(counter, record->size, size);
    record->block = new_block;
    record->size = size;
  }
  allocator_block_table_put(&counter->table, record);
  allocator_block_table_unlock(&counter->table);
}

/**
 * Give a block another size, and measure it.
 *
 * Its record is taken out before the source is asked: as soon as the source has moved
 * the block, another thread can get the old address.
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
static void *counter_resize_measured(struct allocator_counter *counter, void *block, size_t size) {
  struct allocator_block_record record = allocator_block_table_remove(&counter->table, block);
  if (record.block == NULL) {
    // The block isn't from this counter, so there is nothing to measure.
    return counter->source.resize(block, size, counter->source.context);
  }
  void *new_block = counter_resize_within_limit(counter, &record, size);
  counter_put_back(counter, &record, new_block, size);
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
static void counter_free_measured(struct allocator_counter *counter, void *block) {
  struct allocator_block_record record = allocator_block_table_remove(&counter->table, block);

  // The source has the bytes back first. Only then may another thread use them.
  counter->source.release(block, counter->source.context);
  if (record.block == NULL) {
    return;
  }
  allocator_block_table_lock(&counter->table);
  counter_change_bytes(counter, record.size, 0);
  allocator_block_table_unlock(&counter->table);
  allocator_block_table_give_back(&counter->table, &counter->source);
}

/**
 * Allocate a block, and measure it when the counter does that.
 *
 * @param struct allocator_counter *counter
 *   The counter.
 * @param size_t size
 *   The size in bytes.
 *
 * @return void*
 *   The source's block, or NULL.
 */
static void *counter_allocate(struct allocator_counter *counter, size_t size) {
  if (counter->is_measuring == 0) {
    return counter->source.allocate(size, counter->source.context);
  }
  return counter_allocate_measured(counter, size);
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
  size_t call = counter_count_call(counter);
  if (counter_has_to_refuse(counter, call, size)) {
    return NULL;
  }
  void *block = counter_allocate(counter, size);
  if (block != NULL) {
    atomic_fetch_add(&counter->block_count, 1);
  }
  return block;
}

/**
 * Give a block another size, and count the call. It stays one block.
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
  size_t call = counter_count_call(counter);
  if (counter_has_to_refuse(counter, call, size)) {
    return NULL;
  }
  if (counter->is_measuring == 0) {
    return counter->source.resize(block, size, counter->source.context);
  }
  return counter_resize_measured(counter, block, size);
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
  if (counter->is_measuring == 0) {
    counter->source.release(block, counter->source.context);
  } else {
    counter_free_measured(counter, block);
  }
  atomic_fetch_sub(&counter->block_count, 1);
}

/**
 * Choose where the blocks of a counter come from.
 *
 * @param struct allocator_counter *counter
 *   The counter that has to start.
 * @param const struct allocator *source
 *   The source that the caller wants, or NULL for malloc().
 *
 * @return const struct allocator*
 *   The source. NULL when the counter can't start: it is NULL itself, the source lacks a
 *   function or is the counter, or malloc() isn't in this build.
 */
static const struct allocator *counter_choose_source(struct allocator_counter *counter, const struct allocator *source) {
  if (counter == NULL) {
    return NULL;
  }
  struct allocator own_functions = allocator_counter_functions(counter);
  return allocator_source_or_default(source, &own_functions);
}

/** {@inheritdoc} */
int allocator_counter_start(struct allocator_counter *counter, const struct allocator *source) {
  const struct allocator *chosen_source = counter_choose_source(counter, source);
  if (chosen_source == NULL) {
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
int allocator_counter_install(struct allocator_counter *counter) {
  const struct allocator *source = counter_choose_source(counter, NULL);
  if (source == NULL) {
    return 1;
  }

  // The choice comes first: a counter that is in use already keeps its counts then.
  struct allocator functions = allocator_counter_functions(counter);
  int status = allocator_set(&functions);
  if (status != 0) {
    return 1;
  }
  return allocator_counter_start(counter, source);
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
  if (counter == NULL) {
    return allocator_without_functions();
  }
  struct allocator functions = {allocate_and_count, resize_and_count, free_and_count, counter};
  return functions;
}

/** {@inheritdoc} */
size_t allocator_counter_blocks(const struct allocator_counter *counter) {
  if (counter == NULL) {
    return SIZE_MAX;
  }
  return atomic_load(&counter->block_count);
}

/** {@inheritdoc} */
size_t allocator_counter_calls(const struct allocator_counter *counter) {
  if (counter == NULL) {
    return SIZE_MAX;
  }
  return atomic_load(&counter->call_count);
}

/** {@inheritdoc} */
size_t allocator_counter_bytes(const struct allocator_counter *counter) {
  if (counter == NULL || counter->is_measuring == 0) {
    return SIZE_MAX;
  }
  return atomic_load(&counter->bytes);
}

/** {@inheritdoc} */
size_t allocator_counter_peak(const struct allocator_counter *counter) {
  if (counter == NULL || counter->is_measuring == 0) {
    return SIZE_MAX;
  }
  return atomic_load(&counter->peak);
}

/** {@inheritdoc} */
int allocator_counter_limit_total(struct allocator_counter *counter, size_t size) {
  if (counter == NULL || counter->is_measuring == 0) {
    return 1;
  }
  allocator_block_table_lock(&counter->table);
  counter->total_limit = size;
  allocator_block_table_unlock(&counter->table);
  return 0;
}

/** {@inheritdoc} */
void allocator_counter_limit_block(struct allocator_counter *counter, size_t size) {
  if (counter == NULL) {
    return;
  }
  atomic_store(&counter->block_limit, size);
}

/**
 * Give the number of a call that comes later.
 *
 * @param const struct allocator_counter *counter
 *   The counter.
 * @param size_t call_number
 *   Its number, counted from now on.
 *
 * @return size_t
 *   Its number since the start of the counter. SIZE_MAX, which no program reaches, when
 *   that doesn't fit, and for 0: no call has this number.
 */
static size_t counter_later_call(const struct allocator_counter *counter, size_t call_number) {
  if (call_number == 0) {
    return SIZE_MAX;
  }
  size_t call_count = atomic_load(&counter->call_count);
  return allocator_size_add(call_count, call_number);
}

/** {@inheritdoc} */
void allocator_counter_fail_once(struct allocator_counter *counter, size_t call_number) {
  if (counter == NULL) {
    return;
  }
  size_t call = counter_later_call(counter, call_number);
  atomic_store(&counter->first_failure, call);
  atomic_store(&counter->last_failure, call);
}

/** {@inheritdoc} */
void allocator_counter_fail_from(struct allocator_counter *counter, size_t call_number) {
  if (counter == NULL) {
    return;
  }
  size_t first_call = counter_later_call(counter, call_number);
  atomic_store(&counter->first_failure, first_call);
  atomic_store(&counter->last_failure, SIZE_MAX);
}

/** {@inheritdoc} */
void allocator_counter_fail_none(struct allocator_counter *counter) {
  if (counter == NULL) {
    return;
  }
  atomic_store(&counter->last_failure, 0);
}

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
   * @var allocator_job job.
   */
  allocator_job job;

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
struct allocator_counter_report allocator_counter_fail_each(struct allocator_counter *counter, allocator_job job, void *context, size_t most_rounds) {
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
