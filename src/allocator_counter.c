#include <stdint.h>
#include "../include/allocator_counter.h"
#include "complete_allocator.h"
#include "default_allocator.h"

/**
 * Count a call that asks for memory, and tell whether it has to fail.
 *
 * @param struct allocator_counter *counter
 *   The counter.
 *
 * @return int
 *   1 when it has to fail; otherwise 0.
 */
static int count_call(struct allocator_counter *counter) {
  size_t call = atomic_fetch_add(&counter->call_count, 1) + 1;
  size_t first_failure = atomic_load(&counter->first_failure);
  size_t last_failure = atomic_load(&counter->last_failure);
  return call >= first_failure && call <= last_failure;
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
  int has_to_fail = count_call(counter);
  if (has_to_fail == 1) {
    return NULL;
  }
  void *block = counter->source.allocate(size, counter->source.context);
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
  int has_to_fail = count_call(counter);
  if (has_to_fail == 1) {
    return NULL;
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
  counter->source.release(block, counter->source.context);
  atomic_fetch_sub(&counter->block_count, 1);
}

/** {@inheritdoc} */
int allocator_counter_start(struct allocator_counter *counter, const struct allocator *source) {
  const struct allocator *chosen_source = source;
  if (source == NULL) {
    chosen_source = allocator_default();
  }
  if (counter == NULL || !allocator_is_complete(chosen_source)) {
    return 1;
  }
  counter->source = *chosen_source;
  atomic_init(&counter->block_count, 0);
  atomic_init(&counter->call_count, 0);
  atomic_init(&counter->first_failure, 0);
  atomic_init(&counter->last_failure, 0);
  return 0;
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

/** {@inheritdoc} */
void allocator_counter_fail_none(struct allocator_counter *counter) {
  atomic_store(&counter->last_failure, 0);
}
