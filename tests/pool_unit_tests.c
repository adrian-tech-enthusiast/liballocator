#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <test.h>
#include "../include/allocator_pool.h"
#include "../include/allocator_strict.h"
#include "chosen_allocator.h"
#include "pool_calls.h"
#include "pool_unit_tests.h"

/**
 * The numbers of these tests are the ones of a 64-bit PC: each block starts at a
 * multiple of 16.
 */
_Static_assert(sizeof(void *) == 8 && _Alignof(max_align_t) == 16, "these tests need a 64-bit PC");

/**
 * An array, a size of the blocks, and whether a pool starts with them.
 */
struct start_case {

  /**
   * What is special about them.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * How far behind a multiple of 16 the array starts.
   *
   * @var size_t offset.
   */
  size_t offset;

  /**
   * The size of the array in bytes.
   *
   * @var size_t size.
   */
  size_t size;

  /**
   * The largest request that the pool has to give.
   *
   * @var size_t block_size.
   */
  size_t block_size;

  /**
   * The number of blocks; 0 when no pool can start.
   *
   * @var size_t expected_count.
   */
  size_t expected_count;
};

/**
 * The arrays.
 */
static const struct start_case start_cases[] = {
  {"one block of 16 bytes", 0, 16, 16, 1},
  {"one byte less than a block", 0, 15, 16, 0},
  {"three blocks and a rest", 0, 63, 16, 3},
  {"a block of 1 byte takes 16", 0, 48, 1, 3},
  {"a block of 17 bytes takes 32", 0, 95, 17, 2},
  {"a block as large as the array", 0, 64, 64, 1},
  {"a block larger than the array", 0, 64, 65, 0},
  {"a block of SIZE_MAX bytes", 0, 64, SIZE_MAX, 0},
  {"a block of no size", 0, 64, 0, 0},
  {"an array that starts 1 byte late", 1, 31, 16, 1},
  {"one byte less than that", 1, 30, 16, 0},
  {"an array that starts 15 bytes late", 15, 17, 16, 1},
  {"an array that ends before the first multiple of 16", 1, 14, 16, 0},
  {"an array of no size", 0, 0, 16, 0},
};

/**
 * Start a pool in each array of the table, and with something missing.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_start(void) {
  _Alignas(16) unsigned char memory[96];
  struct allocator_pool pool;
  int failure_count = 0;
  size_t case_count = sizeof(start_cases) / sizeof(start_cases[0]);
  for (size_t i = 0; i < case_count; i++) {
    const struct start_case *test = &start_cases[i];
    int status = allocator_pool_start(&pool, memory + test->offset, test->size, test->block_size);
    int is_right = status == (test->expected_count == 0);
    if (is_right && status == 0) {
      size_t block_count = allocator_pool_capacity(&pool);
      is_right = block_count == test->expected_count;
    }
    failure_count += unit_test_report("allocator_pool_start()", is_right, test->name);
  }

  int no_pool_status = allocator_pool_start(NULL, memory, sizeof(memory), 16);
  int no_memory_status = allocator_pool_start(&pool, NULL, sizeof(memory), 16);
  failure_count += unit_test_report("allocator_pool_start()", no_pool_status == 1, "no pool");
  failure_count += unit_test_report("allocator_pool_start()", no_memory_status == 1, "no array");
  return failure_count;
}

/**
 * Give pools a larger allocator that they have to refuse, and one that they take.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_set_larger(void) {
  _Alignas(16) unsigned char memory[32];
  struct allocator_pool pool;
  const struct allocator *plain = plain_allocator();
  struct allocator incomplete = *plain;
  incomplete.release = NULL;
  int start_status = allocator_pool_start(&pool, memory, sizeof(memory), 16);
  struct allocator own_functions = allocator_pool_functions(&pool);
  int null_status = allocator_pool_set_larger(&pool, NULL);
  int incomplete_status = allocator_pool_set_larger(&pool, &incomplete);
  int own_status = allocator_pool_set_larger(&pool, &own_functions);
  int right_status = allocator_pool_set_larger(&pool, plain);
  int second_status = allocator_pool_set_larger(&pool, plain);
  int failure_count = unit_test_report("allocator_pool_set_larger()", null_status == 1, "no allocator is refused");
  failure_count += unit_test_report("allocator_pool_set_larger()", incomplete_status == 1, "one that can't free is refused");
  failure_count += unit_test_report("allocator_pool_set_larger()", own_status == 1, "the pool itself is refused");
  failure_count += unit_test_report("allocator_pool_set_larger()", start_status == 0 && right_status == 0, "a whole one is set after all that");
  failure_count += unit_test_report("allocator_pool_set_larger()", second_status == 1, "a second one is refused");
  return failure_count;
}

/**
 * Give a pool a larger allocator after its first block.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_late_larger(void) {
  _Alignas(16) unsigned char memory[32];
  struct allocator_pool pool;
  int start_status = allocator_pool_start(&pool, memory, sizeof(memory), 16);
  struct allocator functions = allocator_pool_functions(&pool);
  void *block = functions.allocate(1, &pool);
  if (start_status != 0 || block == NULL) {
    return unit_test_report("allocator_pool_set_larger()", 0, "a pool with a block");
  }
  functions.release(block, &pool);
  const struct allocator *plain = plain_allocator();
  int status = allocator_pool_set_larger(&pool, plain);
  void *large_block = functions.allocate(17, &pool);
  return unit_test_report("allocator_pool_set_larger()", status == 1 && large_block == NULL, "after the first block, it is refused");
}

/**
 * Take every block of a pool, and take them again after they were freed.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_blocks(void) {
  _Alignas(16) unsigned char memory[97];
  struct allocator_pool pool;
  int status = allocator_pool_start(&pool, memory + 1, 96, 24);
  if (status != 0) {
    return unit_test_report("the pool", 0, "an array of 96 bytes that starts late");
  }

  // The first block starts at 16, and each takes 32 bytes.
  struct allocator functions = allocator_pool_functions(&pool);
  size_t start_peak = allocator_pool_needed_blocks(&pool);
  void *first = functions.allocate(24, &pool);
  void *second = functions.allocate(1, &pool);
  void *third = functions.allocate(24, &pool);
  int is_in_a_row = first == memory + 16 && second == memory + 48;
  int failure_count = unit_test_report("the pool", is_in_a_row, "two blocks stand in a row");
  failure_count += unit_test_report("the pool", third == NULL, "a third one doesn't fit");
  if (first == NULL || second == NULL) {
    return failure_count;
  }
  size_t full_peak = allocator_pool_needed_blocks(&pool);
  functions.release(first, &pool);
  functions.release(second, &pool);
  void *again = functions.allocate(24, &pool);
  void *other_again = functions.allocate(24, &pool);
  void *none = functions.allocate(24, &pool);
  size_t last_peak = allocator_pool_needed_blocks(&pool);
  int is_same = again == second && other_again == first;
  failure_count += unit_test_report("the pool", is_same, "the block that was freed last comes first");
  failure_count += unit_test_report("the pool", none == NULL, "it is empty again after both");
  failure_count += unit_test_report("allocator_pool_needed_blocks()", start_peak == 0, "0 without a block");
  failure_count += unit_test_report("allocator_pool_needed_blocks()", full_peak == 2 && last_peak == 2, "2 blocks, also when they are taken again");
  return failure_count;
}

/**
 * Free a block and take it again, while there are others that were never given.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_reuse(void) {
  _Alignas(16) unsigned char memory[48];
  struct allocator_pool pool;
  int status = allocator_pool_start(&pool, memory, sizeof(memory), 16);
  if (status != 0) {
    return unit_test_report("a block that is used again", 0, "an array of 48 bytes");
  }
  struct allocator functions = allocator_pool_functions(&pool);
  void *first = functions.allocate(16, &pool);
  if (first == NULL) {
    return unit_test_report("a block that is used again", 0, "a block");
  }
  functions.release(first, &pool);
  void *again = functions.allocate(16, &pool);
  size_t peak = allocator_pool_needed_blocks(&pool);
  int failure_count = unit_test_report("a block that is used again", again == first, "it comes before a new one");
  failure_count += unit_test_report("a block that is used again", peak == 1, "one block is enough for both calls");
  return failure_count;
}

/**
 * Let the only block of a pool move to malloc(). AddressSanitizer sees when more is
 * copied than the block has: there is nothing behind it.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_last_block(void) {
  _Alignas(16) unsigned char memory[16];
  struct allocator_pool pool;
  const struct allocator *plain = plain_allocator();
  int start_failures = allocator_pool_start(&pool, memory, sizeof(memory), 16);
  start_failures += allocator_pool_set_larger(&pool, plain);
  if (start_failures > 0) {
    return unit_test_report("the last block", 0, "an array of 16 bytes");
  }
  struct allocator functions = allocator_pool_functions(&pool);
  char *text = functions.allocate(16, &pool);
  if (text == NULL) {
    return unit_test_report("the last block", 0, "a block of 16 bytes");
  }
  memcpy(text, "sixteen letters", 16);
  char *moved = functions.resize(text, 1000, &pool);
  if (moved == NULL) {
    return unit_test_report("the last block", 0, "a block of 1000 bytes from malloc()");
  }
  int difference = strcmp(moved, "sixteen letters");
  functions.release(moved, &pool);
  return unit_test_report("the last block", difference == 0, "it moves to malloc() with its bytes");
}

/**
 * Let a block of 20 bytes move to a block of 21. Its place in the pool has 32, so
 * AddressSanitizer sees when more is copied than the 20 that were asked for.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_smaller_request(void) {
  _Alignas(16) unsigned char memory[32];
  struct allocator_pool pool;
  const struct allocator *plain = plain_allocator();
  int start_failures = allocator_pool_start(&pool, memory, sizeof(memory), 20);
  start_failures += allocator_pool_set_larger(&pool, plain);
  if (start_failures > 0) {
    return unit_test_report("a block of 20 bytes", 0, "an array of 32 bytes");
  }
  struct allocator functions = allocator_pool_functions(&pool);
  char *text = functions.allocate(20, &pool);
  if (text == NULL) {
    return unit_test_report("a block of 20 bytes", 0, "a block");
  }
  memcpy(text, "only twenty letters", 20);
  char *moved = functions.resize(text, 21, &pool);
  if (moved == NULL) {
    return unit_test_report("a block of 20 bytes", 0, "a block of 21 bytes from malloc()");
  }
  int difference = strcmp(moved, "only twenty letters");
  functions.release(moved, &pool);
  return unit_test_report("a block of 20 bytes", difference == 0, "it moves to one of 21 with its bytes");
}

/**
 * Ask for sizes around the largest one, without a larger allocator.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_sizes(void) {
  _Alignas(16) unsigned char memory[64];
  struct allocator_pool pool;
  int status = allocator_pool_start(&pool, memory, sizeof(memory), 20);
  if (status != 0) {
    return unit_test_report("a size for a pool", 0, "an array of 64 bytes");
  }
  struct allocator functions = allocator_pool_functions(&pool);
  void *too_large = functions.allocate(21, &pool);
  char *text = functions.allocate(20, &pool);
  if (text == NULL) {
    return unit_test_report("a size for a pool", 0, "a block of 20 bytes");
  }
  memcpy(text, "nineteen characters", 20);
  void *smaller = functions.resize(text, 1, &pool);
  void *larger = functions.resize(text, 20, &pool);
  void *refused = functions.resize(text, 21, &pool);
  int difference = strcmp(text, "nineteen characters");
  int failure_count = unit_test_report("a size for a pool", too_large == NULL, "one byte more than a block has is refused");
  failure_count += unit_test_report("a size for a pool", smaller == text && larger == text, "a block stays for every size that fits");
  failure_count += unit_test_report("a size for a pool", refused == NULL, "a new size that doesn't fit is refused");
  failure_count += unit_test_report("a size for a pool", difference == 0, "the block is as it was after all that");
  return failure_count;
}

/**
 * Put a pool with blocks of 16 bytes in front of one with blocks of 64. Both arrays
 * touch each other, so an address at the border has to be told apart.
 *
 * @param int is_small_first
 *   1 when the small blocks stand before the large ones in memory; otherwise 0.
 * @param const char *name
 *   What to call it.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_two_pools(int is_small_first, const char *name) {
  _Alignas(16) unsigned char memory[160];
  unsigned char *small_memory = memory + 128;
  unsigned char *large_memory = memory;
  if (is_small_first) {
    small_memory = memory;
    large_memory = memory + 32;
  }
  struct allocator_pool small_pool;
  struct allocator_pool large_pool;
  int start_failures = allocator_pool_start(&large_pool, large_memory, 128, 64);
  struct allocator large_functions = allocator_pool_functions(&large_pool);
  start_failures += allocator_pool_start(&small_pool, small_memory, 32, 16);
  start_failures += allocator_pool_set_larger(&small_pool, &large_functions);
  if (start_failures > 0) {
    return unit_test_report(name, 0, "both pools start");
  }

  // A small block that grows moves to the other pool, and stays there.
  struct allocator functions = allocator_pool_functions(&small_pool);
  char *text = functions.allocate(16, &small_pool);
  void *neighbour = functions.allocate(16, &small_pool);
  void *none = functions.allocate(1, &small_pool);
  if (text == NULL || neighbour == NULL) {
    return unit_test_report(name, 0, "two small blocks");
  }
  memcpy(text, "sixteen letters", 16);
  char *moved = functions.resize(text, 17, &small_pool);
  if (moved == NULL) {
    return unit_test_report(name, 0, "a block that has to move");
  }
  int difference = strcmp(moved, "sixteen letters");
  void *shrunk = functions.resize(moved, 1, &small_pool);
  void *old_place = functions.allocate(16, &small_pool);
  int failure_count = unit_test_report(name, none == NULL, "a small request doesn't take a large block");
  failure_count += unit_test_report(name, (unsigned char *)moved == large_memory && difference == 0, "a block that grows moves with its bytes");
  failure_count += unit_test_report(name, shrunk == moved, "it stays there when it shrinks");
  failure_count += unit_test_report(name, old_place == text, "its old place is free");

  // The second large block is the last one, and each block goes back to its pool.
  void *last = functions.allocate(64, &small_pool);
  void *refused = functions.resize(old_place, 64, &small_pool);
  failure_count += unit_test_report(name, last == large_memory + 64 && refused == NULL, "without a large block, a small one can't grow");
  if (last == NULL) {
    return failure_count;
  }
  functions.release(neighbour, &small_pool);
  functions.release(moved, &small_pool);
  void *large_again = functions.allocate(64, &small_pool);
  void *small_again = functions.allocate(16, &small_pool);
  failure_count += unit_test_report(name, large_again == moved && small_again == neighbour, "each block goes back to its own pool");
  size_t small_peak = allocator_pool_needed_blocks(&small_pool);
  size_t large_peak = allocator_pool_needed_blocks(&large_pool);
  failure_count += unit_test_report(name, small_peak == 2 && large_peak == 2, "each pool counts its own blocks");
  return failure_count;
}

/**
 * Keep the kind of the last mistake: an allocator_report.
 *
 * @param const struct allocator_finding *finding
 *   What the strict allocator found.
 * @param void *context
 *   Where the mistake goes.
 */
static void keep_mistake(const struct allocator_finding *finding, void *context) {
  enum allocator_mistake *mistake = context;
  *mistake = finding->mistake;
}

/**
 * Make the two mistakes that a pool can't see, with a strict allocator in front of it.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_strict(void) {
  _Alignas(16) unsigned char memory[1024];
  struct allocator_pool pool;
  struct allocator_strict strict;
  enum allocator_mistake mistake = ALLOCATOR_NO_MISTAKE;
  const struct allocator *plain = plain_allocator();
  int start_failures = allocator_pool_start(&pool, memory, sizeof(memory), 128);
  start_failures += allocator_pool_set_larger(&pool, plain);
  struct allocator pool_functions = allocator_pool_functions(&pool);
  start_failures += allocator_strict_start(&strict, &pool_functions, 1000);
  allocator_strict_set_report(&strict, keep_mistake, &mistake);
  if (start_failures > 0) {
    return unit_test_report("a strict allocator on a pool", 0, "both start");
  }
  struct allocator functions = allocator_strict_functions(&strict);
  unsigned char *block = functions.allocate(20, &strict);
  if (block == NULL) {
    return unit_test_report("a strict allocator on a pool", 0, "a block");
  }
  functions.release(block + 4, &strict);
  enum allocator_mistake inside_mistake = mistake;
  functions.release(block, &strict);
  functions.release(block, &strict);
  int failure_count = unit_test_report("a strict allocator on a pool", inside_mistake == ALLOCATOR_UNKNOWN_BLOCK, "it finds a free inside a block");
  failure_count += unit_test_report("a strict allocator on a pool", mistake == ALLOCATOR_USED_AFTER_FREE, "it finds a block that is freed twice");
  size_t mistake_count = allocator_strict_finish(&strict);
  failure_count += unit_test_report("a strict allocator on a pool", mistake_count == 2, "it finds nothing else");
  return failure_count;
}

/** {@inheritdoc} */
int run_pool_unit_tests(void) {
  int failure_count = test_start();
  failure_count += test_set_larger();
  failure_count += test_late_larger();
  failure_count += test_blocks();
  failure_count += test_reuse();
  failure_count += test_last_block();
  failure_count += test_smaller_request();
  failure_count += test_sizes();
  failure_count += test_two_pools(1, "a pool before the larger one");
  failure_count += test_two_pools(0, "a pool behind the larger one");
  failure_count += test_strict();
  size_t wrong_count = run_pool_calls(13, 1000000);
  failure_count += unit_test_report("three pools", wrong_count == 0, "a million random calls: no byte has two owners, and every block is free at the end");
  if (failure_count > 0) {
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
