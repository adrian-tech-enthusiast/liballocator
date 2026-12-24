#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <test.h>
#include "../../../include/allocator.h"
#include "../../../include/allocator_arena.h"
#include "../../../include/allocator_pool.h"
#include "../../../tests/chosen_allocator.h"
#include "../../../tests/peak_calls.h"
#include "../../../tests/pool_calls.h"

/**
 * Here the alignment is smaller than the 16 bytes of a piece's own fields.
 */
_Static_assert(sizeof(size_t) == 8 && _Alignof(max_align_t) == 8, "compile this with -mlong-double-64");

/**
 * The largest array for two blocks, and the largest block in it.
 */
#define LARGEST_ARRAY 160
#define LARGEST_BLOCK 48

/**
 * Start an arena in the smallest array, and in one that is a byte smaller: 16
 * bytes stand before the block, and 16 are for it. In an array that starts one
 * byte late, 7 are lost.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_smallest_array(void) {
  _Alignas(16) unsigned char memory[48];
  struct allocator_arena arena;
  int status = allocator_arena_start(&arena, memory, 32);
  int late_status = allocator_arena_start(&arena, memory + 1, 39);
  int small_status = allocator_arena_start(&arena, memory, 31);
  int late_small_status = allocator_arena_start(&arena, memory + 1, 38);
  int is_started = status == 0 && late_status == 0;
  int is_refused = small_status == 1 && late_small_status == 1;
  int failure_count = unit_test_report("an alignment of 8", is_started, "the smallest array");
  failure_count += unit_test_report("an alignment of 8", is_refused, "one byte less");
  return failure_count;
}

/**
 * Put two blocks into an arena, one after the other, and fill both.
 *
 * @param unsigned char *memory
 *   The array.
 * @param size_t size
 *   Its size in bytes.
 * @param size_t first_size
 *   The size of the first block.
 * @param size_t second_size
 *   The size of the second one.
 *
 * @return int
 *   0 when each block is aligned and keeps its bytes, or when there is no room.
 */
static int fill_two_blocks(unsigned char *memory, size_t size, size_t first_size, size_t second_size) {
  struct allocator_arena arena;
  int status = allocator_arena_start(&arena, memory, size);
  if (status != 0) {
    return 0;
  }
  struct allocator functions = allocator_arena_functions(&arena);
  unsigned char *first = functions.allocate(first_size, &arena);
  if (first == NULL) {
    return 0;
  }
  memset(first, 'a', first_size);
  unsigned char *second = functions.allocate(second_size, &arena);
  if (second == NULL) {
    return 0;
  }
  memset(second, 'b', second_size);
  int is_aligned = (uintptr_t)first % 8 == 0 && (uintptr_t)second % 8 == 0;
  int is_kept = first[0] == 'a' && first[first_size - 1] == 'a';
  return is_aligned && is_kept ? 0 : 1;
}

/**
 * Put two blocks of every size into arrays of every size, at each of 16
 * addresses. Each array ends where its block of malloc() ends, so that
 * AddressSanitizer sees a write behind it.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_every_size(void) {
  int wrong_count = 0;
  for (size_t place = 0; place < 16 * LARGEST_ARRAY; place++) {
    size_t offset = place % 16;
    size_t size = place / 16 + 1;
    unsigned char *memory = malloc(offset + size);
    if (memory == NULL) {
      return 1;
    }
    for (size_t pair = 0; pair < LARGEST_BLOCK * LARGEST_BLOCK; pair++) {
      size_t first_size = pair % LARGEST_BLOCK + 1;
      size_t second_size = pair / LARGEST_BLOCK + 1;
      wrong_count += fill_two_blocks(memory + offset, size, first_size, second_size);
    }
    free(memory);
  }
  return unit_test_report("an alignment of 8", wrong_count == 0, "two blocks of every size, in arrays of every size");
}

/**
 * Make random calls in arenas that are as small as they can be.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_random_calls(void) {
  unsigned char *memory = malloc(100000);
  if (memory == NULL) {
    return 1;
  }
  size_t wrong_count = 0;
  for (uint64_t seed = 1; seed <= 10; seed++) {
    wrong_count += run_calls_in_peak(memory, seed);
  }
  free(memory);
  return unit_test_report("an alignment of 8", wrong_count == 0, "random calls, in arrays that are just large enough");
}

/**
 * Start a pool with blocks of 8 bytes, the smallest there are: a free one holds an
 * address. Then let three pools behind each other answer many calls.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_pools(void) {
  _Alignas(16) unsigned char memory[32];
  struct allocator_pool pool;
  int status = allocator_pool_start(&pool, memory + 1, 31, 1, NULL);
  if (status != 0) {
    return unit_test_report("an alignment of 8", 0, "a pool in an array of 31 bytes");
  }
  struct allocator functions = allocator_pool_functions(&pool);
  void *first = functions.allocate(1, &pool);
  void *second = functions.allocate(1, &pool);
  size_t block_count = allocator_pool_blocks(&pool);
  int is_in_a_row = first == memory + 8 && second == memory + 16 && block_count == 3;
  int failure_count = unit_test_report("an alignment of 8", is_in_a_row, "three blocks of 8 bytes, in an array that starts late");
  size_t wrong_count = run_pool_calls(8, 200000);
  failure_count += unit_test_report("an alignment of 8", wrong_count == 0, "random calls in three pools");
  return failure_count;
}

/**
 * Run the arena on a machine that aligns to 8 bytes.
 *
 * @return int
 *   EXIT_SUCCESS, or EXIT_FAILURE when a test failed.
 */
int main(void) {
  // The random calls go to the arena through this one.
  const struct allocator *chosen = chosen_allocator();
  int status = allocator_set(chosen);
  if (status != 0) {
    return EXIT_FAILURE;
  }
  int failure_count = test_smallest_array();
  failure_count += test_every_size();
  failure_count += test_random_calls();
  failure_count += test_pools();
  if (failure_count > 0) {
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
