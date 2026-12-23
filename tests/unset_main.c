#include <stdio.h>
#include <stdlib.h>
#include "../include/allocator.h"
#include "../include/allocator_counter.h"

/**
 * An allocator that must never be asked.
 *
 * @param size_t size
 *   Not used.
 * @param void *context
 *   Not used.
 *
 * @return void*
 *   NULL.
 */
static void *allocate_nothing(size_t size, void *context) {
  (void)size;
  (void)context;
  return NULL;
}

/**
 * The same for another size.
 *
 * @param void *block
 *   Not used.
 * @param size_t size
 *   Not used.
 * @param void *context
 *   Not used.
 *
 * @return void*
 *   NULL.
 */
static void *resize_nothing(void *block, size_t size, void *context) {
  (void)block;
  (void)size;
  (void)context;
  return NULL;
}

/**
 * The same for a block to free.
 *
 * @param void *block
 *   Not used.
 * @param void *context
 *   Not used.
 */
static void free_nothing(void *block, void *context) {
  (void)block;
  (void)context;
}

/**
 * Use the library as a program does that sets no allocator, and try to set one
 * after the first block. It needs a program of its own: an allocator is set
 * once in each.
 *
 * @return int
 *   EXIT_SUCCESS when there is a block of each size; otherwise EXIT_FAILURE.
 */
int main(void) {
  int *numbers = allocator_allocate(2, sizeof(int));
  if (numbers == NULL) {
    return EXIT_FAILURE;
  }
  numbers[0] = 1;
  numbers[1] = 2;

  // The block would go back to the wrong allocator.
  const struct allocator late_allocator = {allocate_nothing, resize_nothing, free_nothing, NULL};
  int late_status = allocator_set(&late_allocator);
  printf("allocator_set() after the first block gives %d.\n", late_status);

  // C's own functions are still there.
  int *more_numbers = allocator_resize(numbers, 3, sizeof(int));
  if (more_numbers == NULL) {
    allocator_free(numbers);
    return EXIT_FAILURE;
  }
  more_numbers[2] = 3;
  printf("The numbers are %d, %d and %d.\n", more_numbers[0], more_numbers[1], more_numbers[2]);
  allocator_free(more_numbers);

  // A counter without a source takes them too.
  struct allocator_counter counter;
  int start_status = allocator_counter_start(&counter, NULL);
  if (start_status != 0) {
    return EXIT_FAILURE;
  }
  struct allocator functions = allocator_counter_functions(&counter);
  void *block = functions.allocate(1, functions.context);
  size_t block_count = allocator_counter_blocks(&counter);
  printf("The counter has %zu block.\n", block_count);
  if (block != NULL) {
    functions.release(block, functions.context);
  }
  return EXIT_SUCCESS;
}
