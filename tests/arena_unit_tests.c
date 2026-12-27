/**
 * @file arena_unit_tests.c
 * @brief Test where an arena puts its blocks, what it refuses, and what it counts.
 */

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <test.h>
#include "../include/allocator.h"
#include "../include/allocator_arena.h"
#include "arena_unit_tests.h"
#include "block_steps.h"
#include "chosen_allocator.h"
#include "random_calls.h"

/**
 * The numbers of these tests are the ones of a 64-bit PC: 16 bytes stand before
 * each block, and each block starts at a multiple of 16.
 */
_Static_assert(sizeof(size_t) == 8 && _Alignof(max_align_t) == 16, "these tests need a 64-bit PC");

/**
 * The size of the arena that has room for every random call.
 */
#define LARGE_SIZE 100000

/**
 * How many random calls one run makes, and how large their blocks are at most.
 */
#define RANDOM_CALL_COUNT 500
#define LARGEST_RANDOM_SIZE 1000

/**
 * How many runs of random calls there are, each with a seed of its own.
 */
#define RANDOM_RUN_COUNT 10

/**
 * The size of the arena in the tests that count: 320 bytes, of which one block can have
 * 304.
 */
#define COUNTED_SIZE 320

/**
 * An array, and whether an arena starts in it.
 */
struct start_case {

  /**
   * What is special about the array.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * How far behind a multiple of 16 it starts.
   *
   * @var size_t offset.
   */
  size_t offset;

  /**
   * Its size in bytes.
   *
   * @var size_t size.
   */
  size_t size;

  /**
   * What allocator_arena_start() has to give.
   *
   * @var int expected_status.
   */
  int expected_status;
};

/**
 * The arrays. The smallest arena has 32 bytes: 16 before the block, and 16 for
 * it. What stands before the first multiple of 16 comes on top.
 */
static const struct start_case start_cases[] = {
  {"the smallest array", 0, 32, 0},
  {"one byte less", 0, 31, 1},
  {"the smallest array that starts 1 byte later", 1, 47, 0},
  {"one byte less than that", 1, 46, 1},
  {"the smallest array that starts 15 bytes later", 15, 33, 0},
  {"one byte less than that one", 15, 32, 1},
  {"an array that ends before the first multiple of 16", 1, 14, 1},
  {"an array of no size", 0, 0, 1},
};

/**
 * An array, and what an arena in it has to answer.
 */
struct arena_script {

  /**
   * What the steps show, for the lines of the test.
   *
   * @var const char *subject.
   */
  const char *subject;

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
   * The steps. Their places count from the start of the array.
   *
   * @var const struct block_step *steps.
   */
  const struct block_step *steps;

  /**
   * The number of steps.
   *
   * @var size_t step_count.
   */
  size_t step_count;
};

/**
 * Fill an arena of 160 bytes to its last byte, and ask for one byte more.
 */
static const struct block_step full_steps[] = {
  {"one byte more than fits", ALLOCATE, 0, 145, REFUSED},
  {"SIZE_MAX bytes", ALLOCATE, 0, SIZE_MAX, REFUSED},
  {"exactly what fits", ALLOCATE, 0, 144, 16},
  {"one byte beside the block", ALLOCATE, 1, 1, REFUSED},
  {"one byte more for the block", RESIZE, 0, 145, REFUSED},
  {"SIZE_MAX bytes for the block", RESIZE, 0, SIZE_MAX, REFUSED},
  {"the block is as it was, and is freed", FREE, 0, 0, 0},
  {"the same block again, after it was freed", ALLOCATE, 0, 144, 16},
};

/**
 * Fill an arena whose array starts one byte behind a multiple of 16. Its first
 * 15 bytes are lost, so 144 of 160 can be used.
 */
static const struct block_step late_steps[] = {
  {"one byte more than fits", ALLOCATE, 0, 129, REFUSED},
  {"exactly what fits", ALLOCATE, 0, 128, 31},
};

/**
 * Free blocks, and use their places again. The first three take pieces of 64 bytes, with
 * 128 free ones behind them.
 */
static const struct block_step reuse_steps[] = {
  {"the first block", ALLOCATE, 0, 48, 16},
  {"the second one stands behind it", ALLOCATE, 1, 33, 80},
  {"the third one stands behind both", ALLOCATE, 2, 48, 144},
  {"the second one leaves a gap", FREE, 1, 0, 0},
  {"a gap that is too small stays free", ALLOCATE, 3, 49, 208},
  {"a block of the same size takes the gap", ALLOCATE, 1, 48, 80},
  {"the first one leaves a gap", FREE, 0, 0, 0},
  {"the second one leaves a gap beside it", FREE, 1, 0, 0},
  {"two gaps side by side are one", ALLOCATE, 0, 112, 16},
  {"the last one is freed", FREE, 3, 0, 0},
  {"the first one is freed", FREE, 0, 0, 0},
  {"the one between them is freed", FREE, 2, 0, 0},
  {"all of it, after everything was freed", ALLOCATE, 0, 304, 16},
};

/**
 * Give a block other sizes, in its place and in another one. It starts with a piece of
 * 64 bytes, and a neighbour with another one stands behind it.
 */
static const struct block_step resize_steps[] = {
  {"a block", ALLOCATE, 0, 48, 16},
  {"its neighbour", ALLOCATE, 1, 48, 80},
  {"a smaller block stays in its place", RESIZE, 0, 16, 16},
  {"what it leaves can be used", ALLOCATE, 2, 16, 48},
  {"and is freed again", FREE, 2, 0, 0},
  {"a larger one stays too, when there is room behind it", RESIZE, 0, 48, 16},
  {"a block moves behind its neighbour, with its bytes", RESIZE, 0, 100, 144},
  {"its old place is free", ALLOCATE, 2, 48, 16},
  {"one byte more than there is room for", RESIZE, 0, 177, REFUSED},
  {"exactly as much as there is room for", RESIZE, 0, 176, 144},
  {"the bytes are the same after both", FREE, 0, 0, 0},
};

/**
 * Let the last block of the array move to its start. ASan and Valgrind see when more is
 * copied than the block has: there is nothing behind it. The pieces have 192 and 128
 * bytes.
 */
static const struct block_step last_block_steps[] = {
  {"a block before it", ALLOCATE, 0, 176, 16},
  {"it ends with the array", ALLOCATE, 1, 112, 208},
  {"the block before it is freed", FREE, 0, 0, 0},
  {"it moves to the start of the array, with its bytes", RESIZE, 1, 160, 16},
};

/**
 * Every script.
 */
static const struct arena_script scripts[] = {
  {"a full arena", 0, 160, full_steps, sizeof(full_steps) / sizeof(full_steps[0])},
  {"an array that starts late", 1, 160, late_steps, sizeof(late_steps) / sizeof(late_steps[0])},
  {"a place that is used again", 0, 320, reuse_steps, sizeof(reuse_steps) / sizeof(reuse_steps[0])},
  {"another size", 0, 320, resize_steps, sizeof(resize_steps) / sizeof(resize_steps[0])},
  {"the last block", 0, 320, last_block_steps, sizeof(last_block_steps) / sizeof(last_block_steps[0])},
};

/**
 * A step, and what the arena has to count after it.
 */
struct counted_step {

  /**
   * The step.
   *
   * @var struct block_step step.
   */
  struct block_step step;

  /**
   * What allocator_arena_needed_size() has to give: the highest end of a piece so far,
   * and 15 bytes for the start of the array.
   *
   * @var size_t needed_size.
   */
  size_t needed_size;

  /**
   * What allocator_arena_free_bytes() has to give.
   *
   * @var size_t free_bytes.
   */
  size_t free_bytes;

  /**
   * What allocator_arena_largest_block() has to give.
   *
   * @var size_t largest_block.
   */
  size_t largest_block;
};

/**
 * Blocks whose sizes are no multiples of 16. Each piece is rounded up to one.
 */
static const struct counted_step rounded_steps[] = {
  {{"one byte needs 32", ALLOCATE, 0, 1, 16}, 47, 272, 272},
  {{"100 bytes need 128 more", ALLOCATE, 1, 100, 48}, 175, 144, 144},
  {{"the needed size stays when a block is freed", FREE, 0, 0, 0}, 175, 160, 144},
  {{"it stays when every block is freed", FREE, 1, 0, 0}, 175, 304, 304},
  {{"it stays when a smaller block comes", ALLOCATE, 0, 50, 16}, 175, 224, 224},
  {{"it stays when a request is refused", ALLOCATE, 1, 1000, REFUSED}, 175, 224, 224},
};

/**
 * Pieces of 64, 32, 96 and 48 bytes, with 80 free ones behind them, of which some are
 * freed and used again.
 */
static const struct counted_step piece_steps[] = {
  {{"a piece of 64", ALLOCATE, 0, 48, 16}, 79, 240, 240},
  {{"a piece of 32", ALLOCATE, 1, 16, 80}, 111, 208, 208},
  {{"a piece of 96", ALLOCATE, 2, 80, 112}, 207, 112, 112},
  {{"a piece of 48", ALLOCATE, 3, 32, 208}, 255, 64, 64},
  {{"two free pieces: 48 and 64", FREE, 0, 0, 0}, 255, 48 + 64, 64},
  {{"three free pieces: 48, 80 and 64", FREE, 2, 0, 0}, 255, 48 + 80 + 64, 80},
  {{"one byte more than the largest one is refused", ALLOCATE, 2, 81, REFUSED}, 255, 48 + 80 + 64, 80},
  {{"exactly as much gets it", ALLOCATE, 2, 80, 112}, 255, 48 + 64, 64},
  {{"two free pieces side by side are one", FREE, 1, 0, 0}, 255, 80 + 64, 80},
  {{"it can be used up", ALLOCATE, 0, 80, 16}, 255, 64, 64},
  {{"a full arena has 0 free bytes, and no block", ALLOCATE, 1, 64, 256}, 335, 0, 0},
};

/**
 * Start an arena in each array of the table, and in none.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_start(void) {
  _Alignas(16) unsigned char memory[64];
  struct allocator_arena arena;
  int failure_count = 0;
  size_t case_count = sizeof(start_cases) / sizeof(start_cases[0]);
  for (size_t i = 0; i < case_count; i++) {
    const struct start_case *test = &start_cases[i];
    int status = allocator_arena_start(&arena, memory + test->offset, test->size);
    failure_count += unit_test_report("allocator_arena_start()", status == test->expected_status, test->name);
  }
  int no_arena_status = allocator_arena_start(NULL, memory, sizeof(memory));
  int no_memory_status = allocator_arena_start(&arena, NULL, sizeof(memory));
  failure_count += unit_test_report("allocator_arena_start()", no_arena_status == 1, "no arena");
  failure_count += unit_test_report("allocator_arena_start()", no_memory_status == 1, "no array");
  return failure_count;
}

/**
 * Play a script on an arena in an array of exactly its size. ASan and Valgrind see a
 * write behind it.
 *
 * @param const struct arena_script *script
 *   The script.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_script(const struct arena_script *script) {
  unsigned char *start = allocator_allocate(script->offset + script->size, 1);
  if (start == NULL) {
    return unit_test_report(script->subject, 0, "the array");
  }
  unsigned char *memory = start + script->offset;
  struct allocator_arena arena;
  int status = allocator_arena_start(&arena, memory, script->size);
  int failure_count = unit_test_report(script->subject, status == 0, "the arena starts");
  if (status == 0) {
    struct allocator functions = allocator_arena_functions(&arena);
    struct block_player player = create_block_player(script->subject, functions, memory, script->size);
    failure_count += play_block_steps(&player, script->steps, script->step_count);
  }
  allocator_free(start);
  return failure_count;
}

/**
 * Play every script.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_scripts(void) {
  int failure_count = 0;
  for (size_t i = 0; i < sizeof(scripts) / sizeof(scripts[0]); i++) {
    failure_count += test_script(&scripts[i]);
  }
  return failure_count;
}

/**
 * Compare the three numbers of an arena with the expected ones.
 *
 * @param const struct allocator_arena *arena
 *   The arena.
 * @param const struct counted_step *expected
 *   The step that was just played, with the numbers.
 *
 * @return int
 *   The number of tests that failed.
 */
static int check_numbers(const struct allocator_arena *arena, const struct counted_step *expected) {
  size_t needed_size = allocator_arena_needed_size(arena);
  size_t free_bytes = allocator_arena_free_bytes(arena);
  size_t largest_block = allocator_arena_largest_block(arena);
  int failure_count = unit_test_report("allocator_arena_needed_size()", needed_size == expected->needed_size, expected->step.name);
  failure_count += unit_test_report("allocator_arena_free_bytes()", free_bytes == expected->free_bytes, expected->step.name);
  failure_count += unit_test_report("allocator_arena_largest_block()", largest_block == expected->largest_block, expected->step.name);
  return failure_count;
}

/**
 * Compare what an arena counts, before its first block and after each step, with numbers
 * that were worked out by hand.
 *
 * @param const struct counted_step *steps
 *   The steps.
 * @param size_t step_count
 *   The number of steps.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_numbers(const struct counted_step *steps, size_t step_count) {
  static const struct counted_step before = {{"before the first block", FREE, 0, 0, 0}, 0, 304, 304};
  _Alignas(16) unsigned char memory[COUNTED_SIZE];
  struct allocator_arena arena;
  int status = allocator_arena_start(&arena, memory, sizeof(memory));
  if (status != 0) {
    return unit_test_report("the numbers of an arena", 0, "the arena starts");
  }
  struct allocator functions = allocator_arena_functions(&arena);
  struct block_player player = create_block_player("the numbers of an arena", functions, memory, sizeof(memory));
  int failure_count = check_numbers(&arena, &before);
  for (size_t i = 0; i < step_count; i++) {
    failure_count += play_block_step(&player, &steps[i].step);
    failure_count += check_numbers(&arena, &steps[i]);
  }
  return failure_count;
}

/**
 * Count the blocks of 1 to 40 bytes that an arena doesn't align.
 *
 * @param unsigned char *memory
 *   An array of 2,000 bytes, which has room for all of them.
 *
 * @return int
 *   The number of blocks that are missing, or that don't start at a multiple of 16.
 */
static int count_unaligned_blocks(unsigned char *memory) {
  struct allocator_arena arena;
  int status = allocator_arena_start(&arena, memory, 2000);
  if (status != 0) {
    return 1;
  }
  struct allocator functions = allocator_arena_functions(&arena);
  int wrong_count = 0;
  for (size_t size = 1; size <= 40; size++) {
    void *block = functions.allocate(size, functions.context);
    if (block == NULL || (uintptr_t)block % 16 != 0) {
      wrong_count++;
    }
  }
  return wrong_count;
}

/**
 * Look at the address of blocks of many sizes, in arrays that start at each of
 * 16 addresses.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_alignment(void) {
  _Alignas(16) unsigned char memory[2016];
  int wrong_count = 0;
  for (size_t offset = 0; offset < 16; offset++) {
    wrong_count += count_unaligned_blocks(memory + offset);
  }
  return unit_test_report("the arena", wrong_count == 0, "every block is aligned, wherever the array starts");
}

/**
 * Make random calls in an arena.
 *
 * @param unsigned char *memory
 *   Its array.
 * @param size_t size
 *   The size of the array in bytes.
 * @param uint64_t seed
 *   The seed of the calls.
 * @param size_t *needed_size_out
 *   Receives the size that these calls need.
 *
 * @return size_t
 *   The number of bytes that were wrong, and of blocks that weren't there.
 */
static size_t run_calls_in_arena(unsigned char *memory, size_t size, uint64_t seed, size_t *needed_size_out) {
  struct allocator_arena arena;
  int status = allocator_arena_start(&arena, memory, size);
  if (status != 0) {
    return 1;
  }
  struct allocator functions = allocator_arena_functions(&arena);
  choose_allocator(&functions);
  size_t wrong_count = run_random_calls(seed, RANDOM_CALL_COUNT, LARGEST_RANDOM_SIZE);
  choose_allocator(NULL);
  *needed_size_out = allocator_arena_needed_size(&arena);
  return wrong_count;
}

/**
 * Make random calls in an arena of exactly the size that they need, at each of 16
 * addresses.
 *
 * @param size_t needed_size
 *   The size that the arena named for these calls.
 * @param uint64_t seed
 *   Their seed.
 *
 * @return size_t
 *   The number of bytes that were wrong, and of blocks that weren't there.
 */
static size_t run_calls_in_needed_size(size_t needed_size, uint64_t seed) {
  size_t wrong_count = 0;
  for (size_t offset = 0; offset < 16; offset++) {
    unsigned char *memory = allocator_allocate(needed_size + offset, 1);
    if (memory == NULL) {
      return wrong_count + 1;
    }
    size_t same_size = 0;
    wrong_count += run_calls_in_arena(memory + offset, needed_size, seed, &same_size);
    allocator_free(memory);
  }
  return wrong_count;
}

/**
 * Make random calls in a large arena, and again in arrays of the size that it names.
 *
 * @return int
 *   0 when the test passed; otherwise 1.
 */
static int test_needed_size(void) {
  static unsigned char memory[LARGE_SIZE];
  size_t wrong_count = 0;
  for (uint64_t seed = 1; seed <= RANDOM_RUN_COUNT; seed++) {
    size_t needed_size = 0;
    wrong_count += run_calls_in_arena(memory, sizeof(memory), seed, &needed_size);
    wrong_count += run_calls_in_needed_size(needed_size, seed);
  }
  return unit_test_report("allocator_arena_needed_size()", wrong_count == 0, "an array of this size is enough at each of 16 addresses");
}

/** {@inheritdoc} */
int run_arena_unit_tests(void) {
  int failure_count = test_start();
  failure_count += test_scripts();
  failure_count += test_numbers(rounded_steps, sizeof(rounded_steps) / sizeof(rounded_steps[0]));
  failure_count += test_numbers(piece_steps, sizeof(piece_steps) / sizeof(piece_steps[0]));
  failure_count += test_alignment();
  failure_count += test_needed_size();
  return (failure_count == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
