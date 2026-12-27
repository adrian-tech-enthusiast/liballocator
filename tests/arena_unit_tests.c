#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <test.h>
#include "../include/allocator.h"
#include "../include/allocator_arena.h"
#include "arena_unit_tests.h"
#include "chosen_allocator.h"
#include "peak_calls.h"

/**
 * The numbers of these tests are the ones of a 64-bit PC: 16 bytes stand before
 * each block, and each block starts at a multiple of 16.
 */
_Static_assert(sizeof(size_t) == 8 && _Alignof(max_align_t) == 16, "these tests need a 64-bit PC");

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
 * Fill an arena to its last byte, and ask for one byte more. ASan and Valgrind
 * see a write behind the array.
 *
 * @param unsigned char *memory
 *   An array of 160 bytes, which starts at a multiple of 16.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_full(unsigned char *memory) {
  struct allocator_arena arena;
  int status = allocator_arena_start(&arena, memory, 160);
  if (status != 0) {
    return unit_test_report("a full arena", 0, "an arena of 160 bytes");
  }
  struct allocator functions = allocator_arena_functions(&arena);
  void *too_large = functions.allocate(145, &arena);
  void *far_too_large = functions.allocate(SIZE_MAX, &arena);
  unsigned char *block = functions.allocate(144, &arena);
  int failure_count = unit_test_report("a full arena", too_large == NULL, "one byte more than fits");
  failure_count += unit_test_report("a full arena", far_too_large == NULL, "SIZE_MAX bytes");
  failure_count += unit_test_report("a full arena", block == memory + 16, "exactly what fits");
  if (block == NULL) {
    return failure_count;
  }
  memset(block, 'a', 144);
  void *second = functions.allocate(1, &arena);
  void *larger = functions.resize(block, 145, &arena);
  void *far_larger = functions.resize(block, SIZE_MAX, &arena);
  failure_count += unit_test_report("a full arena", second == NULL, "one byte beside the block");
  failure_count += unit_test_report("a full arena", larger == NULL, "one byte more for the block");
  failure_count += unit_test_report("a full arena", far_larger == NULL, "SIZE_MAX bytes for the block");
  int is_unchanged = block[0] == 'a' && block[143] == 'a';
  failure_count += unit_test_report("a full arena", is_unchanged, "the block is as it was");
  functions.release(block, &arena);
  void *again = functions.allocate(144, &arena);
  failure_count += unit_test_report("a full arena", again == memory + 16, "the same block again, after it was freed");
  return failure_count;
}

/**
 * Fill an arena whose array starts one byte behind a multiple of 16. Its first
 * 15 bytes are lost, so 144 of 160 can be used.
 *
 * @param unsigned char *memory
 *   An array of 161 bytes, which starts at a multiple of 16.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_late_start(unsigned char *memory) {
  struct allocator_arena arena;
  int status = allocator_arena_start(&arena, memory + 1, 160);
  if (status != 0) {
    return unit_test_report("an array that starts late", 0, "an arena of 160 bytes");
  }
  struct allocator functions = allocator_arena_functions(&arena);
  void *too_large = functions.allocate(129, &arena);
  void *block = functions.allocate(128, &arena);
  int failure_count = unit_test_report("an array that starts late", too_large == NULL, "one byte more than fits");
  failure_count += unit_test_report("an array that starts late", block == memory + 32, "exactly what fits");
  return failure_count;
}

/**
 * Look at the address of blocks of many sizes, in arrays that start at each of
 * 16 addresses.
 *
 * @param unsigned char *memory
 *   An array of 2,016 bytes.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_alignment(unsigned char *memory) {
  int wrong_count = 0;
  for (size_t offset = 0; offset < 16; offset++) {
    struct allocator_arena arena;
    int status = allocator_arena_start(&arena, memory + offset, 2000);
    struct allocator functions = allocator_arena_functions(&arena);
    for (size_t size = 1; size <= 40 && status == 0; size++) {
      void *block = functions.allocate(size, &arena);
      if (block == NULL || (uintptr_t)block % 16 != 0) {
        wrong_count++;
      }
    }
    wrong_count += status;
  }
  return unit_test_report("the arena", wrong_count == 0, "every block is aligned, wherever the array starts");
}

/**
 * Free blocks, and use their places again.
 *
 * @param unsigned char *memory
 *   An array of 320 bytes, which starts at a multiple of 16.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_reuse(unsigned char *memory) {
  struct allocator_arena arena;
  int status = allocator_arena_start(&arena, memory, 320);
  if (status != 0) {
    return unit_test_report("a place that is used again", 0, "an arena of 320 bytes");
  }

  // Three pieces of 64 bytes, and 128 free ones behind them.
  struct allocator functions = allocator_arena_functions(&arena);
  void *first = functions.allocate(48, &arena);
  void *second = functions.allocate(33, &arena);
  void *third = functions.allocate(48, &arena);
  int is_in_a_row = first == memory + 16 && second == memory + 80 && third == memory + 144;
  int failure_count = unit_test_report("a place that is used again", is_in_a_row, "three blocks stand in a row");
  functions.release(second, &arena);
  void *larger = functions.allocate(49, &arena);
  void *same = functions.allocate(48, &arena);
  failure_count += unit_test_report("a place that is used again", larger == memory + 208, "a gap that is too small stays free");
  failure_count += unit_test_report("a place that is used again", same == memory + 80, "a block of the same size takes the gap");
  functions.release(first, &arena);
  functions.release(same, &arena);
  void *joined = functions.allocate(112, &arena);
  failure_count += unit_test_report("a place that is used again", joined == memory + 16, "two gaps side by side are one");
  functions.release(larger, &arena);
  functions.release(joined, &arena);
  functions.release(third, &arena);
  void *whole = functions.allocate(304, &arena);
  failure_count += unit_test_report("a place that is used again", whole == memory + 16, "all of it, after everything was freed");
  return failure_count;
}

/**
 * Give a block other sizes, in its place and in another one.
 *
 * @param unsigned char *memory
 *   An array of 320 bytes, which starts at a multiple of 16.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_resize(unsigned char *memory) {
  struct allocator_arena arena;
  int status = allocator_arena_start(&arena, memory, 320);
  if (status != 0) {
    return unit_test_report("another size", 0, "an arena of 320 bytes");
  }

  // Two pieces of 64 bytes, and 192 free ones behind them.
  struct allocator functions = allocator_arena_functions(&arena);
  char *text = functions.allocate(48, &arena);
  void *neighbour = functions.allocate(48, &arena);
  if (text == NULL || neighbour == NULL) {
    return unit_test_report("another size", 0, "two blocks");
  }
  memcpy(text, "sixteen letters", 16);
  void *smaller = functions.resize(text, 16, &arena);
  void *gap = functions.allocate(16, &arena);
  int failure_count = unit_test_report("another size", smaller == text, "a smaller block stays in its place");
  failure_count += unit_test_report("another size", gap == memory + 48, "what it leaves can be used");
  functions.release(gap, &arena);
  void *larger = functions.resize(text, 48, &arena);
  failure_count += unit_test_report("another size", larger == text, "a larger one stays too, when there is room behind it");

  // The neighbour stands in the way now.
  char *moved = functions.resize(text, 100, &arena);
  if (moved == NULL) {
    return failure_count + unit_test_report("another size", 0, "a block that has to move");
  }
  void *old_place = functions.allocate(48, &arena);
  int difference = strcmp(moved, "sixteen letters");
  failure_count += unit_test_report("another size", (unsigned char *)moved == memory + 144, "a block moves behind its neighbour");
  failure_count += unit_test_report("another size", difference == 0, "it takes its bytes with it");
  failure_count += unit_test_report("another size", old_place == memory + 16, "its old place is free");
  void *too_large = functions.resize(moved, 177, &arena);
  void *largest = functions.resize(moved, 176, &arena);
  difference = strcmp(moved, "sixteen letters");
  failure_count += unit_test_report("another size", too_large == NULL, "one byte more than there is room for");
  failure_count += unit_test_report("another size", largest == moved, "exactly as much as there is room for");
  failure_count += unit_test_report("another size", difference == 0, "the bytes are the same after both");
  return failure_count;
}

/**
 * Let the last block of the array move to its start. ASan and Valgrind see when
 * more is copied than the block has: there is nothing behind it.
 *
 * @param unsigned char *memory
 *   An array of 320 bytes, which starts at a multiple of 16.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_last_block(unsigned char *memory) {
  struct allocator_arena arena;
  int status = allocator_arena_start(&arena, memory, 320);
  if (status != 0) {
    return unit_test_report("the last block", 0, "an arena of 320 bytes");
  }

  // Pieces of 192 and 128 bytes.
  struct allocator functions = allocator_arena_functions(&arena);
  void *first = functions.allocate(176, &arena);
  unsigned char *last = functions.allocate(112, &arena);
  if (first == NULL || last == NULL) {
    return unit_test_report("the last block", 0, "two blocks");
  }
  memset(last, 'z', 112);
  functions.release(first, &arena);
  unsigned char *moved = functions.resize(last, 160, &arena);
  int failure_count = unit_test_report("the last block", moved == memory + 16, "it moves to the start of the array");
  if (moved != NULL) {
    int has_all = moved[0] == 'z' && moved[111] == 'z';
    failure_count += unit_test_report("the last block", has_all, "it takes its bytes with it");
  }
  return failure_count;
}

/**
 * Compare the peak with numbers that were worked out by hand.
 *
 * @param unsigned char *memory
 *   An array of 320 bytes, which starts at a multiple of 16.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_peak(unsigned char *memory) {
  struct allocator_arena arena;
  int status = allocator_arena_start(&arena, memory, 320);
  if (status != 0) {
    return unit_test_report("allocator_arena_needed_size()", 0, "an arena of 320 bytes");
  }
  struct allocator functions = allocator_arena_functions(&arena);
  size_t start_peak = allocator_arena_needed_size(&arena);
  void *first = functions.allocate(1, &arena);
  size_t first_peak = allocator_arena_needed_size(&arena);
  void *second = functions.allocate(100, &arena);
  size_t second_peak = allocator_arena_needed_size(&arena);
  functions.release(first, &arena);
  functions.release(second, &arena);
  functions.allocate(50, &arena);
  functions.allocate(1000, &arena);
  size_t last_peak = allocator_arena_needed_size(&arena);
  int failure_count = unit_test_report("allocator_arena_needed_size()", start_peak == 0, "0 without a block");
  failure_count += unit_test_report("allocator_arena_needed_size()", first_peak == 32 + 15, "one byte needs 32, and 15 for the start");
  failure_count += unit_test_report("allocator_arena_needed_size()", second_peak == 32 + 128 + 15, "100 bytes need 128 more");
  failure_count += unit_test_report("allocator_arena_needed_size()", last_peak == 32 + 128 + 15, "it stays when blocks are freed, or refused");
  return failure_count;
}

/**
 * Compare the free bytes of an arena, and its largest free block, with numbers that
 * were worked out by hand.
 *
 * @param unsigned char *memory
 *   An array of 320 bytes, which starts at a multiple of 16.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_free_bytes(unsigned char *memory) {
  struct allocator_arena arena;
  int status = allocator_arena_start(&arena, memory, 320);
  if (status != 0) {
    return unit_test_report("the free bytes", 0, "an arena of 320 bytes");
  }
  struct allocator functions = allocator_arena_functions(&arena);
  size_t start_bytes = allocator_arena_free_bytes(&arena);
  size_t start_largest = allocator_arena_largest_block(&arena);
  int failure_count = unit_test_report("the free bytes", start_bytes == 304 && start_largest == 304, "one free piece: all but the 16 bytes before a block");

  // Pieces of 64, 32, 96 and 48 bytes, and 80 free ones behind them.
  void *first = functions.allocate(48, &arena);
  void *second = functions.allocate(16, &arena);
  void *third = functions.allocate(80, &arena);
  void *fourth = functions.allocate(32, &arena);
  int has_first_two = first != NULL && second != NULL;
  if (has_first_two == 0 || third == NULL || fourth == NULL) {
    return failure_count + unit_test_report("the free bytes", 0, "four blocks");
  }
  functions.release(first, &arena);
  functions.release(third, &arena);
  size_t pieces_bytes = allocator_arena_free_bytes(&arena);
  size_t pieces_largest = allocator_arena_largest_block(&arena);
  failure_count += unit_test_report("the free bytes", pieces_bytes == 48 + 80 + 64, "three free pieces: 48, 80 and 64");
  failure_count += unit_test_report("the largest block", pieces_largest == 80, "three free pieces: the one of 80");
  void *too_large = functions.allocate(81, &arena);
  void *largest = functions.allocate(80, &arena);
  failure_count += unit_test_report("the largest block", too_large == NULL && largest == third, "a block of this size fits, and one byte more doesn't");

  // The first two pieces side by side count as one.
  functions.release(second, &arena);
  size_t joined_bytes = allocator_arena_free_bytes(&arena);
  size_t joined_largest = allocator_arena_largest_block(&arena);
  failure_count += unit_test_report("the free bytes", joined_bytes == 80 + 64 && joined_largest == 80, "two free pieces side by side are one");
  void *whole_start = functions.allocate(80, &arena);
  void *whole_end = functions.allocate(64, &arena);
  size_t full_bytes = allocator_arena_free_bytes(&arena);
  size_t full_largest = allocator_arena_largest_block(&arena);
  failure_count += unit_test_report("the free bytes", whole_start == first && whole_end != NULL, "both pieces can be used up");
  failure_count += unit_test_report("the free bytes", full_bytes == 0 && full_largest == 0, "0 in a full arena, and no block");
  return failure_count;
}

/** {@inheritdoc} */
int run_arena_unit_tests(void) {
  int failure_count = test_start();

  // One array of exactly the size that each test needs.
  unsigned char *full_memory = allocator_allocate(160, 1);
  unsigned char *memory = allocator_allocate(320, 1);
  unsigned char *large_memory = allocator_allocate(100000, 1);
  if (full_memory != NULL && memory != NULL && large_memory != NULL) {
    failure_count += test_full(full_memory);
    failure_count += test_late_start(memory);
    failure_count += test_alignment(large_memory);
    failure_count += test_reuse(memory);
    failure_count += test_resize(memory);
    failure_count += test_last_block(memory);
    failure_count += test_peak(memory);
    failure_count += test_free_bytes(memory);
    size_t wrong_count = 0;
    for (uint64_t seed = 1; seed <= 10; seed++) {
      wrong_count += run_calls_in_peak(large_memory, seed);
    }
    failure_count += unit_test_report("allocator_arena_needed_size()", wrong_count == 0, "an array of this size is enough at each of 16 addresses");
  } else {
    failure_count++;
  }
  allocator_free(full_memory);
  allocator_free(memory);
  allocator_free(large_memory);
  if (failure_count > 0) {
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
