#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../include/allocator.h"
#include "random_unit_tests.h"
#include "report.h"

/**
 * The blocks that can be in use at once.
 */
#define SLOT_COUNT 40

/**
 * The largest block, in bytes.
 */
#define LARGEST_SIZE 3000

/**
 * The calls of one run.
 */
#define STEP_COUNT 5000

/**
 * The runs, each with a seed of its own, from 1 on.
 */
#define SEED_COUNT 3

/**
 * A block, and what every byte of it has to be.
 */
struct slot {

  /**
   * The block, or NULL when the slot is empty.
   *
   * @var unsigned char *bytes.
   */
  unsigned char *bytes;

  /**
   * Its size in bytes.
   *
   * @var size_t size.
   */
  size_t size;

  /**
   * What each byte holds.
   *
   * @var unsigned char mark.
   */
  unsigned char mark;
};

/**
 * Give the next random number, with the xorshift generator of G. Marsaglia
 * (2003), 13, 7 and 17.
 *
 * @param uint64_t *state
 *   The last number, never 0.
 *
 * @return uint64_t
 *   The next number.
 */
static uint64_t next_random(uint64_t *state) {
  *state ^= *state << 13;
  *state ^= *state >> 7;
  *state ^= *state << 17;
  return *state;
}

/**
 * Count the bytes of a slot that are not what they have to be.
 *
 * @param const struct slot *slot
 *   The slot.
 * @param size_t size
 *   How many bytes to look at.
 *
 * @return size_t
 *   The number of wrong bytes.
 */
static size_t count_wrong_bytes(const struct slot *slot, size_t size) {
  size_t wrong_count = 0;
  for (size_t i = 0; i < size; i++) {
    if (slot->bytes[i] != slot->mark) {
      wrong_count++;
    }
  }
  return wrong_count;
}

/**
 * Give a slot a block of another size, and count the bytes that got lost.
 *
 * @param struct slot *slot
 *   The slot. An empty one gets a new block.
 * @param size_t size
 *   The new size.
 * @param unsigned char mark
 *   What its bytes hold from now on.
 *
 * @return size_t
 *   The number of wrong bytes; 1 when there was no block.
 */
static size_t resize_slot(struct slot *slot, size_t size, unsigned char mark) {
  unsigned char *bytes = allocator_resize(slot->bytes, size, 1);
  if (bytes == NULL) {
    return 1;
  }
  size_t kept_size = size;
  if (slot->size < size) {
    kept_size = slot->size;
  }
  slot->bytes = bytes;
  size_t wrong_count = count_wrong_bytes(slot, kept_size);

  // Fill it anew, to its last byte.
  slot->size = size;
  slot->mark = mark;
  memset(bytes, mark, size);
  return wrong_count;
}

/**
 * Free the block of a slot, and count its wrong bytes first.
 *
 * @param struct slot *slot
 *   The slot. It is empty afterwards.
 *
 * @return size_t
 *   The number of wrong bytes.
 */
static size_t empty_slot(struct slot *slot) {
  size_t wrong_count = count_wrong_bytes(slot, slot->size);
  allocator_free(slot->bytes);
  slot->bytes = NULL;
  slot->size = 0;
  return wrong_count;
}

/**
 * Make random calls, and free what is left at the end.
 *
 * @param uint64_t seed
 *   The seed, never 0.
 *
 * @return size_t
 *   The number of bytes that were wrong, and of calls that gave no block.
 */
static size_t run_random_calls(uint64_t seed) {
  struct slot slots[SLOT_COUNT] = {{NULL, 0, 0}};
  uint64_t state = seed;
  size_t wrong_count = 0;
  for (int step = 0; step < STEP_COUNT; step++) {
    size_t slot_index = next_random(&state) % SLOT_COUNT;
    size_t size = next_random(&state) % LARGEST_SIZE + 1;
    unsigned char mark = (unsigned char)(next_random(&state) % 256);
    uint64_t choice = next_random(&state) % 3;

    // One call in three frees, one allocates anew, and one resizes.
    if (choice < 2) {
      wrong_count += empty_slot(&slots[slot_index]);
    }
    if (choice > 0) {
      wrong_count += resize_slot(&slots[slot_index], size, mark);
    }
  }
  for (size_t i = 0; i < SLOT_COUNT; i++) {
    wrong_count += empty_slot(&slots[i]);
  }
  return wrong_count;
}

/** {@inheritdoc} */
int run_random_unit_tests(void) {
  int failure_count = 0;
  for (uint64_t seed = 1; seed <= SEED_COUNT; seed++) {
    char name[80];
    size_t wrong_count = run_random_calls(seed);
    snprintf(name, sizeof(name), "%d random calls with seed %d lose no byte", STEP_COUNT, (int)seed);
    failure_count += report_check("all three functions", wrong_count == 0, name);
  }
  if (failure_count > 0) {
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
