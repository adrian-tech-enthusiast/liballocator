#include <stdio.h>
#include <stdlib.h>
#include <allocator.h>

/**
 * Ask for a block without an allocator, in a library that was built without
 * malloc().
 *
 * @return int
 *   EXIT_SUCCESS when there is none; otherwise EXIT_FAILURE.
 */
int main(void) {
  void *block = allocator_allocate(1, 1);
  if (block != NULL) {
    printf("[Failed] allocator_allocate(): there is a block, and nobody set an allocator.\n");
    return EXIT_FAILURE;
  }
  printf("[Passed] allocator_allocate(): no block without an allocator.\n");
  return EXIT_SUCCESS;
}
