#include <stdatomic.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <threads.h>
#include <prng.h>
#include <test.h>
#include "../include/allocator_counter.h"
#include "../src/block_table.h"
#include "block_table_unit_tests.h"
#include "chosen_allocator.h"

/**
 * The most blocks of a random run, and the bytes between two addresses.
 */
#define MOST_BLOCKS 2000
#define ADDRESS_DISTANCE 16

/**
 * What gives the addresses. Nothing is read or written there.
 */
static unsigned char addresses[MOST_BLOCKS * ADDRESS_DISTANCE];

/**
 * The size of each block that is in the table, or 0. The table is compared with
 * this list.
 */
static size_t expected_sizes[MOST_BLOCKS];

/**
 * A table that a thread waits for.
 */
struct locked_table {

  /**
   * The table.
   *
   * @var struct allocator_block_table table.
   */
  struct allocator_block_table table;

  /**
   * 1 as soon as the thread is about to take the lock.
   *
   * @var atomic_int is_waiting.
   */
  atomic_int is_waiting;

  /**
   * 1 as soon as the thread has the lock.
   *
   * @var atomic_int is_done.
   */
  atomic_int is_done;
};

/**
 * A source that lets another thread be faster: before it gives its first block, it
 * reserves places in the same table. A table never resizes a block.
 */
struct slow_source {

  /**
   * The table.
   *
   * @var struct allocator_block_table *table.
   */
  struct allocator_block_table *table;

  /**
   * Where the blocks come from.
   *
   * @var struct allocator source.
   */
  struct allocator source;

  /**
   * How many places the other thread reserves.
   *
   * @var int place_count.
   */
  int place_count;
};

/**
 * Compare what the table has of a block with the list.
 *
 * @param const struct allocator_block_table *table
 *   The table.
 * @param size_t index
 *   The index of the block.
 *
 * @return size_t
 *   0 when it is right; otherwise 1.
 */
static size_t compare_block(const struct allocator_block_table *table, size_t index) {
  const void *block = addresses + index * ADDRESS_DISTANCE;
  const struct allocator_block_record *record = allocator_block_table_find(table, block);
  if (record == NULL) {
    return expected_sizes[index] != 0;
  }
  return record->block != block || record->size != expected_sizes[index];
}

/**
 * Put a block into the table that isn't there, or take it out.
 *
 * @param struct allocator_block_table *table
 *   The table.
 * @param const struct allocator *source
 *   Where its memory comes from.
 * @param size_t index
 *   The index of the block.
 * @param size_t size
 *   The size of a new block, not 0.
 *
 * @return size_t
 *   0 when it went well; otherwise 1.
 */
static size_t change_block(struct allocator_block_table *table, const struct allocator *source, size_t index, size_t size) {
  void *block = addresses + index * ADDRESS_DISTANCE;
  if (expected_sizes[index] == 0) {
    struct allocator_block_record record = {.block = block, .size = size};
    int status = allocator_block_table_reserve(table, source);
    if (status != 0) {
      return 1;
    }
    allocator_block_table_put(table, &record);
    expected_sizes[index] = size;
    return 0;
  }
  struct allocator_block_record *found = allocator_block_table_find(table, block);
  if (found == NULL) {
    return 1;
  }
  struct allocator_block_record record = allocator_block_table_take(table, found);
  allocator_block_table_give_back(table, source);
  size_t is_wrong = record.block != block || record.size != expected_sizes[index];
  expected_sizes[index] = 0;
  return is_wrong;
}

/**
 * Put blocks in and take them out by chance.
 *
 * @param size_t block_count
 *   How many different blocks there are, at most MOST_BLOCKS.
 * @param size_t step_count
 *   How many times to change one.
 * @param const char *name
 *   What is tested.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_random_blocks(size_t block_count, size_t step_count, const char *name) {
  struct allocator_counter counter;
  const struct allocator *plain = plain_allocator();
  int start_status = allocator_counter_start(&counter, plain);
  struct allocator source = allocator_counter_functions(&counter);
  struct allocator_block_table table;
  struct prng prng;
  allocator_block_table_start(&table);
  prng_seed(&prng, 10);
  memset(expected_sizes, 0, sizeof(expected_sizes));
  size_t wrong_count = 0;
  for (size_t step = 1; step <= step_count; step++) {
    size_t index = (size_t)prng_next_below(&prng, block_count);
    size_t other_index = (size_t)prng_next_below(&prng, block_count);
    wrong_count += change_block(&table, &source, index, step);
    wrong_count += compare_block(&table, index);
    wrong_count += compare_block(&table, other_index);
  }
  for (size_t i = 0; i < block_count; i++) {
    wrong_count += compare_block(&table, i);
    if (expected_sizes[i] != 0) {
      wrong_count += change_block(&table, &source, i, 1);
    }
  }
  size_t left_count = allocator_counter_blocks(&counter);
  int failure_count = unit_test_report("the table and a list have the same blocks", start_status == 0 && wrong_count == 0, name);
  failure_count += unit_test_report("without a block, the table needs no memory", left_count == 0 && table.capacity == 0, name);
  return failure_count;
}

/**
 * Reserve places until the table has to grow, without memory for that. Then take
 * a record out and put it back.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_no_memory(void) {
  struct allocator_counter counter;
  const struct allocator *plain = plain_allocator();
  int start_status = allocator_counter_start(&counter, plain);
  struct allocator source = allocator_counter_functions(&counter);
  struct allocator_block_table table;
  allocator_block_table_start(&table);
  allocator_counter_fail_once(&counter, 1);
  int empty_status = allocator_block_table_reserve(&table, &source);
  int failure_count = unit_test_report("no memory for the first table", start_status == 0 && empty_status == 1, "it is refused");

  // The first one takes memory, and it is enough for some more.
  memset(expected_sizes, 0, sizeof(expected_sizes));
  size_t wrong_count = change_block(&table, &source, 0, 1);
  allocator_counter_fail_from(&counter, 1);
  size_t block_count = 1;
  while (block_count < MOST_BLOCKS && change_block(&table, &source, block_count, block_count + 1) == 0) {
    block_count++;
  }
  failure_count += unit_test_report("no memory for a larger table", block_count == table.capacity / 2, "half of the places can be used");
  struct allocator_block_record *found = allocator_block_table_find(&table, addresses);
  if (found == NULL) {
    return failure_count + 1;
  }
  struct allocator_block_record record = allocator_block_table_take(&table, found);
  allocator_block_table_put(&table, &record);
  for (size_t i = 0; i < block_count; i++) {
    wrong_count += compare_block(&table, i);
  }
  failure_count += unit_test_report("no memory for a larger table", wrong_count == 0, "a record that was taken out can go back");
  for (size_t i = 0; i < block_count; i++) {
    wrong_count += change_block(&table, &source, i, 1);
  }
  size_t left_count = allocator_counter_blocks(&counter);
  failure_count += unit_test_report("no memory for a larger table", wrong_count == 0 && left_count == 0, "every record is still there");
  return failure_count;
}

/**
 * Reserve places for another thread, then give a block.
 *
 * @param size_t size
 *   The size in bytes.
 * @param void *context
 *   The struct slow_source.
 *
 * @return void*
 *   The block, or NULL.
 */
static void *allocate_slowly(size_t size, void *context) {
  struct slow_source *slow = context;
  int place_count = slow->place_count;
  slow->place_count = 0;
  for (int i = 0; i < place_count; i++) {
    int status = allocator_block_table_reserve(slow->table, &slow->source);
    if (status != 0) {
      return NULL;
    }
  }
  return slow->source.allocate(size, slow->source.context);
}

/**
 * Free a block of the slow source.
 *
 * @param void *block
 *   The block.
 * @param void *context
 *   The struct slow_source.
 */
static void free_slowly(void *block, void *context) {
  struct slow_source *slow = context;
  slow->source.release(block, slow->source.context);
}

/**
 * Let another thread make the table larger while one asks for the memory to do
 * the same.
 *
 * @param int place_count
 *   How many places the other thread reserves.
 * @param const char *name
 *   What is tested.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_faster_thread(int place_count, const char *name) {
  struct allocator_counter counter;
  struct allocator_block_table table;
  const struct allocator *plain = plain_allocator();
  int start_status = allocator_counter_start(&counter, plain);
  allocator_block_table_start(&table);
  struct allocator counting = allocator_counter_functions(&counter);
  struct slow_source slow = {&table, counting, place_count};
  struct allocator source = {allocate_slowly, NULL, free_slowly, &slow};
  int status = allocator_block_table_reserve(&table, &source);
  size_t block_count = allocator_counter_blocks(&counter);
  int is_reserved = start_status == 0 && status == 0 && table.reserved_count == (size_t)place_count + 1;
  int failure_count = unit_test_report("another thread is faster", is_reserved, name);
  failure_count += unit_test_report("another thread is faster, and half of the table is free", table.capacity / 2 >= table.reserved_count, name);
  failure_count += unit_test_report("another thread is faster, and one array is left", block_count == 1, name);

  while (table.reserved_count > 0) {
    allocator_block_table_give_back(&table, &source);
  }
  block_count = allocator_counter_blocks(&counter);
  failure_count += unit_test_report("another thread is faster, and none is left at the end", block_count == 0, name);
  return failure_count;
}

/**
 * Take the lock that another thread has.
 *
 * @param void *argument
 *   The struct locked_table.
 *
 * @return int
 *   0.
 */
static int wait_for_lock(void *argument) {
  struct locked_table *locked = argument;
  atomic_store(&locked->is_waiting, 1);
  allocator_block_table_lock(&locked->table);
  atomic_store(&locked->is_done, 1);
  allocator_block_table_unlock(&locked->table);
  return 0;
}

/**
 * Hold the lock while another thread wants it.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_lock(void) {
  struct locked_table locked;
  allocator_block_table_start(&locked.table);
  atomic_init(&locked.is_waiting, 0);
  atomic_init(&locked.is_done, 0);
  allocator_block_table_lock(&locked.table);
  thrd_t thread;
  int create_status = thrd_create(&thread, wait_for_lock, &locked);
  if (create_status != thrd_success) {
    return unit_test_report("the lock", 0, "the other thread starts");
  }
  while (atomic_load(&locked.is_waiting) == 0) {
    thrd_yield();
  }

  // Time enough for the other thread to try it many times.
  const struct timespec duration = {0, 50000000};
  thrd_sleep(&duration, NULL);
  int is_done_early = atomic_load(&locked.is_done);
  allocator_block_table_unlock(&locked.table);
  int join_status = thrd_join(thread, NULL);
  int is_done = atomic_load(&locked.is_done);
  int failure_count = unit_test_report("the lock", is_done_early == 0, "another thread waits for it");
  failure_count += unit_test_report("the lock", join_status == thrd_success && is_done == 1, "then the other thread gets it");
  return failure_count;
}

/**
 * Ask for a place in a table whose next size doesn't fit.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_largest_table(void) {
  struct allocator_counter counter;
  struct allocator_block_table table;
  const struct allocator *plain = plain_allocator();
  int start_status = allocator_counter_start(&counter, plain);
  struct allocator counting = allocator_counter_functions(&counter);
  allocator_block_table_start(&table);
  table.capacity = SIZE_MAX / 2 + 1;
  table.reserved_count = table.capacity / 2;
  int status = allocator_block_table_reserve(&table, &counting);
  size_t call_count = allocator_counter_calls(&counter);
  int is_same = table.reserved_count == table.capacity / 2 && table.records == NULL;
  int failure_count = unit_test_report("the largest table", start_status == 0 && status == 1 && is_same, "it can't grow");
  failure_count += unit_test_report("the largest table", call_count == 0, "the source is never asked");
  return failure_count;
}

/** {@inheritdoc} */
int run_block_table_unit_tests(void) {
  int failure_count = test_random_blocks(32, 20000, "at most 32 blocks, in the smallest table");
  failure_count += test_random_blocks(MOST_BLOCKS, 20000, "at most 2000 blocks");
  failure_count += test_no_memory();
  failure_count += test_faster_thread(1, "one place");
  failure_count += test_faster_thread(32, "all places of its table");
  failure_count += test_faster_thread(33, "a table that is larger than ours");
  failure_count += test_lock();
  failure_count += test_largest_table();
  if (failure_count > 0) {
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
