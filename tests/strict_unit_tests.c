#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <test.h>
#include "../include/allocator_arena.h"
#include "../include/allocator_counter.h"
#include "../include/allocator_strict.h"
#include "chosen_allocator.h"
#include "strict_unit_tests.h"

/**
 * The bytes of both guards of a block, as in src/allocator_strict.c.
 */
#define GUARDS_SIZE (4 * _Alignof(max_align_t))

/**
 * More than all tests need, so that every freed block is kept back.
 */
#define LARGE_KEPT_SIZE 100000

/**
 * A strict allocator whose blocks come from malloc(), through a counter that sees
 * them.
 */
struct strict_setup {

  /**
   * The counter behind the strict allocator.
   *
   * @var struct allocator_counter counter.
   */
  struct allocator_counter counter;

  /**
   * The strict allocator.
   *
   * @var struct allocator_strict strict.
   */
  struct allocator_strict strict;

  /**
   * Its functions.
   *
   * @var struct allocator functions.
   */
  struct allocator functions;

  /**
   * How many findings there are of each kind of mistake.
   *
   * @var size_t finding_counts[ALLOCATOR_BLOCK_LEFT + 1].
   */
  size_t finding_counts[ALLOCATOR_BLOCK_LEFT + 1];

  /**
   * The request of the last finding.
   *
   * @var size_t last_request_number.
   */
  size_t last_request_number;

  /**
   * A block that is freed once more while a mistake is told, or NULL.
   *
   * @var void *block_to_free.
   */
  void *block_to_free;
};

/**
 * Count a finding. When the test asks for it, free a block at this moment, as
 * another thread could.
 *
 * @param const struct allocator_finding *finding
 *   The finding.
 * @param void *context
 *   The struct strict_setup.
 */
static void count_finding(const struct allocator_finding *finding, void *context) {
  struct strict_setup *setup = context;
  setup->finding_counts[finding->mistake]++;
  setup->last_request_number = finding->request_number;
  void *block = setup->block_to_free;
  if (block != NULL) {
    setup->block_to_free = NULL;
    setup->functions.release(block, setup->functions.context);
  }
}

/**
 * Start a strict allocator on a counter.
 *
 * @param struct strict_setup *setup
 *   Gets both.
 * @param size_t kept_size
 *   How many bytes of freed blocks are kept back.
 *
 * @return int
 *   0 when both are started; otherwise 1.
 */
static int start_setup(struct strict_setup *setup, size_t kept_size) {
  memset(setup->finding_counts, 0, sizeof(setup->finding_counts));
  setup->last_request_number = 0;
  setup->block_to_free = NULL;
  const struct allocator *plain = plain_allocator();
  int counter_status = allocator_counter_start(&setup->counter, plain);
  struct allocator counting = allocator_counter_functions(&setup->counter);
  int strict_status = allocator_strict_start(&setup->strict, &counting, kept_size);
  allocator_strict_set_report(&setup->strict, count_finding, setup);
  setup->functions = allocator_strict_functions(&setup->strict);
  return unit_test_report("the strict allocator", counter_status == 0 && strict_status == 0, "it starts");
}

/**
 * Finish a strict allocator, and check that it went well.
 *
 * @param struct strict_setup *setup
 *   The strict allocator.
 * @param size_t expected_count
 *   The mistakes that there have to be.
 * @param const char *name
 *   What was tested.
 *
 * @return int
 *   The number of tests that failed.
 */
static int finish_setup(struct strict_setup *setup, size_t expected_count, const char *name) {
  size_t mistake_count = allocator_strict_finish(&setup->strict);
  size_t block_count = allocator_counter_blocks(&setup->counter);
  int failure_count = unit_test_report("the number of mistakes", mistake_count == expected_count, name);
  failure_count += unit_test_report("the source has every block back", block_count == 0, name);
  return failure_count;
}

/**
 * Start strict allocators that are refused: each one lacks one thing.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_start(void) {
  struct allocator_strict strict;
  const struct allocator *plain = plain_allocator();
  struct allocator without_resize = *plain;
  without_resize.resize = NULL;
  int strict_status = allocator_strict_start(NULL, plain, 0);
  int source_status = allocator_strict_start(&strict, &without_resize, 0);
  int failure_count = unit_test_report("allocator_strict_start()", strict_status == 1, "no strict allocator is refused");
  failure_count += unit_test_report("allocator_strict_start()", source_status == 1, "a source that can't resize is refused");
  return failure_count;
}

/**
 * Damage each byte near a block, one after the other: those of the guards that
 * are as far away as the alignment, and those of the block itself once it is
 * freed.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_every_byte(void) {
  struct strict_setup setup;
  int failure_count = start_setup(&setup, LARGE_KEPT_SIZE);
  const ptrdiff_t size = 13;
  const ptrdiff_t distance = _Alignof(max_align_t);
  unsigned char *block = setup.functions.allocate((size_t)size, setup.functions.context);
  if (block == NULL) {
    return failure_count + 1;
  }
  for (ptrdiff_t i = 1; i <= distance; i++) {
    block[-i] ^= 1;
    allocator_strict_check(&setup.strict);
    block[size - 1 + i] ^= 1;
    allocator_strict_check(&setup.strict);
  }
  size_t near_count = (size_t)distance;
  int is_near_told = setup.finding_counts[ALLOCATOR_WRITTEN_BEFORE] == near_count && setup.finding_counts[ALLOCATOR_WRITTEN_BEHIND] == near_count;
  failure_count += unit_test_report("a byte near a block", is_near_told, "each one is told once");

  setup.functions.release(block, setup.functions.context);
  for (ptrdiff_t i = 0; i < size; i++) {
    block[i] ^= 1;
    allocator_strict_check(&setup.strict);
  }
  size_t freed_count = setup.finding_counts[ALLOCATOR_WRITTEN_AFTER_FREE];
  failure_count += unit_test_report("a byte of a freed block", freed_count == (size_t)size, "each one is told once");
  size_t expected_count = 2 * near_count + (size_t)size;
  failure_count += finish_setup(&setup, expected_count, "nothing is told a second time");
  return failure_count;
}

/**
 * Free five blocks of the same size, and see when the first one goes back.
 *
 * @param size_t kept_size
 *   How many bytes are kept back.
 * @param size_t kept_count
 *   How many blocks that has to be, at most 4.
 * @param const char *name
 *   What is tested.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_kept_blocks(size_t kept_size, size_t kept_count, const char *name) {
  struct strict_setup setup;
  int failure_count = start_setup(&setup, kept_size);
  unsigned char *blocks[5];
  for (int i = 0; i < 5; i++) {
    blocks[i] = setup.functions.allocate(100, setup.functions.context);
    if (blocks[i] == NULL) {
      return failure_count + 1;
    }
  }

  // A damage of the first block is told when it goes, so it goes first.
  size_t told_after = 0;
  for (size_t i = 0; i < 5; i++) {
    setup.functions.release(blocks[i], setup.functions.context);
    if (i == 0 && kept_count > 0) {
      blocks[0][50] = 0;
    }
    if (setup.finding_counts[ALLOCATOR_WRITTEN_AFTER_FREE] == 0) {
      told_after = i + 1;
    }
  }

  // The counter also sees the table.
  size_t block_count = allocator_counter_blocks(&setup.counter);
  size_t expected_block_count = 0;
  size_t expected_mistakes = 0;
  if (kept_count > 0) {
    expected_block_count = kept_count + 1;
    expected_mistakes = 1;
    failure_count += unit_test_report("the oldest block goes first", told_after == kept_count, name);
  }
  failure_count += unit_test_report("the blocks that are kept back", block_count == expected_block_count, name);
  failure_count += finish_setup(&setup, expected_mistakes, name);
  return failure_count;
}

/**
 * Allocate, resize and free, and stop when there is no memory.
 *
 * @param const struct allocator *functions
 *   Where the blocks come from.
 *
 * @return int
 *   0 when it came to the end; 1 when there was no memory, and everything is
 *   freed; 2 when the bytes of a block are wrong.
 */
static int use_three_requests(const struct allocator *functions) {
  char *first_block = functions->allocate(10, functions->context);
  if (first_block == NULL) {
    return 1;
  }
  memcpy(first_block, "123456789", 10);
  char *second_block = functions->allocate(20, functions->context);
  if (second_block == NULL) {
    functions->release(first_block, functions->context);
    return 1;
  }
  int status = 0;
  char *new_block = functions->resize(first_block, 300, functions->context);
  if (new_block == NULL) {
    status = 1;
    new_block = first_block;
  }
  int difference = memcmp(new_block, "123456789", 10);
  if (difference != 0) {
    status = 2;
  }
  functions->release(new_block, functions->context);
  functions->release(second_block, functions->context);
  return status;
}

/**
 * Let the source refuse each of its requests in turn.
 *
 * @param void (*fail)(struct allocator_counter *counter, size_t call_number)
 *   The function that sets the failure.
 * @param const char *name
 *   What is tested.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_no_memory(void (*fail)(struct allocator_counter *counter, size_t call_number), const char *name) {
  int failure_count = 0;
  int status = 1;
  size_t call_number = 1;
  while (status == 1 && call_number <= 10) {
    struct strict_setup setup;
    failure_count += start_setup(&setup, LARGE_KEPT_SIZE);
    fail(&setup.counter, call_number);
    status = use_three_requests(&setup.functions);
    failure_count += finish_setup(&setup, 0, name);
    call_number++;
  }

  // The source gives the table and three blocks. So the fifth failure never comes.
  failure_count += unit_test_report("the source refuses each request once", status == 0 && call_number == 6, name);
  return failure_count;
}

/**
 * Let requests fail, and look at the number of the next one.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_request_numbers(void) {
  struct strict_setup setup;
  int failure_count = start_setup(&setup, 0);
  int unknown_block = 0;
  setup.functions.resize(&unknown_block, 1, setup.functions.context);
  allocator_counter_fail_from(&setup.counter, 1);
  void *refused_block = setup.functions.allocate(1, setup.functions.context);
  allocator_counter_fail_none(&setup.counter);
  void *huge_block = setup.functions.allocate(SIZE_MAX - 1, setup.functions.context);
  void *block = setup.functions.allocate(1, setup.functions.context);
  allocator_strict_finish(&setup.strict);
  int is_refused = refused_block == NULL && huge_block == NULL && block != NULL;
  failure_count += unit_test_report("the number of a request", is_refused && setup.last_request_number == 4, "three that failed count too");
  if (block != NULL) {
    setup.functions.release(block, setup.functions.context);
  }

  // The unknown block, and the one that was left at first.
  failure_count += finish_setup(&setup, 2, "a block can be freed after the end");
  return failure_count;
}

/**
 * Ask for the largest sizes. With the guards, a size could go round to a small
 * one.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_largest_sizes(void) {
  struct strict_setup setup;
  int failure_count = start_setup(&setup, 0);
  void *largest_block = setup.functions.allocate(SIZE_MAX - 1, setup.functions.context);
  void *large_block = setup.functions.allocate(SIZE_MAX - GUARDS_SIZE, setup.functions.context);
  size_t call_count = allocator_counter_calls(&setup.counter);
  int is_refused = largest_block == NULL && large_block == NULL && call_count == 0;
  failure_count += unit_test_report("a size that is too large with the guards", is_refused, "the source is never asked");

  // One byte less fits. The first request is the one for the table.
  allocator_counter_fail_once(&setup.counter, 2);
  void *fitting_block = setup.functions.allocate(SIZE_MAX - GUARDS_SIZE - 1, setup.functions.context);
  call_count = allocator_counter_calls(&setup.counter);
  failure_count += unit_test_report("the largest size that fits", fitting_block == NULL && call_count == 2, "the source is asked");
  failure_count += finish_setup(&setup, 0, "the largest sizes");
  return failure_count;
}

/**
 * Free a block a second time while the first free still looks at it, as two
 * threads can.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_free_during_free(void) {
  struct strict_setup setup;
  int failure_count = start_setup(&setup, LARGE_KEPT_SIZE);
  unsigned char *block = setup.functions.allocate(8, setup.functions.context);
  if (block == NULL) {
    return failure_count + 1;
  }
  block[8] = 0;
  setup.block_to_free = block;
  setup.functions.release(block, setup.functions.context);
  int is_told = setup.finding_counts[ALLOCATOR_WRITTEN_BEHIND] == 1 && setup.finding_counts[ALLOCATOR_USED_AFTER_FREE] == 1;
  failure_count += unit_test_report("two threads free the same block", is_told, "the second one is told");
  failure_count += finish_setup(&setup, 2, "two threads free the same block");
  return failure_count;
}

/**
 * Free blocks when the source gives the address of the last freed one again. An
 * arena does so at once.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_same_address(void) {
  static unsigned char memory[20000];
  struct allocator_arena arena;
  struct allocator_counter counter;
  struct allocator_strict strict;
  int start_failures = allocator_arena_start(&arena, memory, sizeof(memory));
  struct allocator pieces = allocator_arena_functions(&arena);
  start_failures += allocator_counter_start(&counter, &pieces);
  struct allocator counting = allocator_counter_functions(&counter);
  start_failures += allocator_strict_start(&strict, &counting, 0);
  struct allocator functions = allocator_strict_functions(&strict);
  void *first_block = functions.allocate(50, functions.context);
  void *second_block = functions.allocate(50, functions.context);
  if (start_failures > 0 || first_block == NULL || second_block == NULL) {
    return unit_test_report("an address that is given again", 0, "it starts with two blocks");
  }
  uintptr_t first_address = (uintptr_t)first_block;
  functions.release(first_block, functions.context);
  void *third_block = functions.allocate(50, functions.context);
  if (third_block == NULL) {
    return unit_test_report("an address that is given again", 0, "there is a third block");
  }
  uintptr_t third_address = (uintptr_t)third_block;
  functions.release(second_block, functions.context);
  size_t block_count = allocator_counter_blocks(&counter);
  functions.release(third_block, functions.context);
  size_t mistake_count = allocator_strict_finish(&strict);
  size_t left_count = allocator_counter_blocks(&counter);

  // While the third block is in use, the source has given it and the table.
  int failure_count = unit_test_report("an address that is given again", third_address == first_address, "the arena gives it");
  failure_count += unit_test_report("an address that is given again", block_count == 2, "another freed block goes back");
  failure_count += unit_test_report("an address that is given again", mistake_count == 0 && left_count == 0, "nothing is left at the end");
  return failure_count;
}

/**
 * Write behind a block that is never freed. Nobody looks at it again but the end.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_damaged_block_left(void) {
  struct strict_setup setup;
  int failure_count = start_setup(&setup, LARGE_KEPT_SIZE);
  unsigned char *block = setup.functions.allocate(10, setup.functions.context);
  if (block == NULL) {
    return failure_count + 1;
  }
  block[10] ^= 1;
  allocator_strict_finish(&setup.strict);
  size_t behind_count = setup.finding_counts[ALLOCATOR_WRITTEN_BEHIND];
  size_t left_count = setup.finding_counts[ALLOCATOR_BLOCK_LEFT];
  failure_count += unit_test_report("a damaged block that is left", behind_count == 1 && left_count == 1, "both mistakes are told at the end");
  setup.functions.release(block, setup.functions.context);
  failure_count += finish_setup(&setup, 2, "a damaged block that is left");
  return failure_count;
}

/**
 * End twice while a block is left, as after each group of tests, and then with one more.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_second_end(void) {
  struct strict_setup setup;
  int failure_count = start_setup(&setup, LARGE_KEPT_SIZE);
  void *first_block = setup.functions.allocate(10, setup.functions.context);
  size_t first_count = allocator_strict_finish(&setup.strict);
  size_t second_count = allocator_strict_finish(&setup.strict);
  void *second_block = setup.functions.allocate(10, setup.functions.context);
  size_t third_count = allocator_strict_finish(&setup.strict);
  size_t told_count = setup.finding_counts[ALLOCATOR_BLOCK_LEFT];
  if (first_block == NULL || second_block == NULL) {
    return failure_count + 1;
  }
  failure_count += unit_test_report("a second end", first_count == 1 && second_count == 1, "a block that is left counts once");
  failure_count += unit_test_report("a second end", third_count == 2 && told_count == 2, "a block that is left later counts too");
  setup.functions.release(first_block, setup.functions.context);
  setup.functions.release(second_block, setup.functions.context);
  failure_count += finish_setup(&setup, 2, "a second end");
  return failure_count;
}

/**
 * Make a mistake without a function that is told.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_without_report(void) {
  struct allocator_strict strict;
  const struct allocator *plain = plain_allocator();
  int start_status = allocator_strict_start(&strict, plain, 0);
  struct allocator functions = allocator_strict_functions(&strict);
  int unknown_block = 0;
  functions.release(&unknown_block, functions.context);
  size_t mistake_count = allocator_strict_finish(&strict);
  return unit_test_report("without a function that is told", start_status == 0 && mistake_count == 1, "the mistake is counted");
}

/** {@inheritdoc} */
int run_strict_unit_tests(void) {
  const size_t block_size = 100 + GUARDS_SIZE;
  int failure_count = test_start();
  failure_count += test_every_byte();
  failure_count += test_kept_blocks(3 * block_size, 3, "room for three");
  failure_count += test_kept_blocks(3 * block_size - 1, 2, "one byte less than three need");
  failure_count += test_kept_blocks(4 * block_size - 1, 3, "one byte less than four need");
  failure_count += test_kept_blocks(block_size - 1, 0, "one byte less than one needs");
  failure_count += test_kept_blocks(0, 0, "none");
  failure_count += test_no_memory(allocator_counter_fail_once, "one request fails");
  failure_count += test_no_memory(allocator_counter_fail_from, "all later requests fail too");
  failure_count += test_request_numbers();
  failure_count += test_largest_sizes();
  failure_count += test_free_during_free();
  failure_count += test_same_address();
  failure_count += test_damaged_block_left();
  failure_count += test_second_end();
  failure_count += test_without_report();
  if (failure_count > 0) {
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
