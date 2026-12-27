#include "../include/allocator.h"
#include "../include/allocator_arena.h"
#include "chosen_allocator.h"
#include "peak_calls.h"
#include "random_calls.h"

/** {@inheritdoc} */
size_t run_calls_in_peak(unsigned char *memory, uint64_t seed) {
  struct allocator_arena arena;
  int status = allocator_arena_start(&arena, memory, 100000);
  if (status != 0) {
    return 1;
  }
  struct allocator functions = allocator_arena_functions(&arena);
  choose_allocator(&functions);
  size_t wrong_count = run_random_calls(seed, 500, 1000);
  choose_allocator(NULL);
  size_t peak = allocator_arena_needed_size(&arena);
  for (size_t offset = 0; offset < 16; offset++) {
    unsigned char *small_memory = allocator_allocate(peak + offset, 1);
    if (small_memory == NULL) {
      return wrong_count + 1;
    }
    status = allocator_arena_start(&arena, small_memory + offset, peak);
    if (status == 0) {
      choose_allocator(&functions);
      wrong_count += run_random_calls(seed, 500, 1000);
      choose_allocator(NULL);
    }
    wrong_count += (size_t)status;
    allocator_free(small_memory);
  }
  return wrong_count;
}
