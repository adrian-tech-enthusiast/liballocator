/**
 * @file leak_behind_other_headers.c
 * @brief A planted mistake: a block is never freed, and other headers come first.
 */

#include <stdlib.h>
#include <allocator_arena.h>
#include <allocator_counter.h>
#include <allocator.h>

/**
 * Forget to free a block. The other headers come first here, and must not bring
 * the real functions along: the analyzer would not see the leak then.
 *
 * @return int
 *   EXIT_SUCCESS, or EXIT_FAILURE without a block.
 */
static int lose_block(void) {
  int *numbers = allocator_allocate(4, sizeof(int));
  if (numbers == NULL) {
    return EXIT_FAILURE;
  }
  numbers[0] = 1;
  return EXIT_SUCCESS;
}

/**
 * Lose one block.
 *
 * @return int
 *   What lose_block() gives.
 */
int main(void) {
  return lose_block();
}
