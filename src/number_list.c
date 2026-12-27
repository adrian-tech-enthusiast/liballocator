/**
 * @file number_list.c
 * @brief A list of numbers that doubles its memory when it is full.
 */

#include <stdint.h>
#include <string.h>
#include "../include/allocator_size.h"
#include "number_list.h"

/**
 * How many numbers the first memory of a list has room for.
 */
#define FIRST_CAPACITY 64

/**
 * Give the capacity that a full list needs next.
 *
 * @param const struct allocator_number_list *list
 *   The list.
 *
 * @return size_t
 *   Twice the capacity of now, or the first one.
 */
static size_t number_list_next_capacity(const struct allocator_number_list *list) {
  if (list->capacity == 0) {
    return FIRST_CAPACITY;
  }
  return allocator_size_multiply(list->capacity, 2);
}

/**
 * Get larger memory for the numbers of a list.
 *
 * @param const struct allocator_number_list *list
 *   The list.
 * @param size_t size
 *   The size of the memory in bytes.
 * @param const struct allocator *source
 *   Where it comes from.
 *
 * @return size_t*
 *   The memory, with the numbers of the list; NULL when there is none.
 */
static size_t *number_list_resize(const struct allocator_number_list *list, size_t size, const struct allocator *source) {
  if (list->numbers == NULL) {
    return source->allocate(size, source->context);
  }
  return source->resize(list->numbers, size, source->context);
}

/**
 * Make room for one more number.
 *
 * @param struct allocator_number_list *list
 *   The list.
 * @param const struct allocator *source
 *   Where its memory comes from.
 *
 * @return int
 *   0 when there is room; 1 when there is no memory.
 */
static int number_list_make_room(struct allocator_number_list *list, const struct allocator *source) {
  if (list->count < list->capacity) {
    return 0;
  }
  size_t capacity = number_list_next_capacity(list);
  size_t size = allocator_size_multiply(capacity, sizeof(*list->numbers));
  if (size == SIZE_MAX) {
    return 1;
  }
  size_t *numbers = number_list_resize(list, size, source);
  if (numbers == NULL) {
    return 1;
  }
  list->numbers = numbers;
  list->capacity = capacity;
  return 0;
}

/**
 * Find the place of a number in a list that goes from the smallest to the largest.
 *
 * @param const struct allocator_number_list *list
 *   The list.
 * @param size_t number
 *   The number.
 *
 * @return size_t
 *   The index of the first number that isn't smaller; the count of the list when all
 *   are.
 */
static size_t number_list_find_place(const struct allocator_number_list *list, size_t number) {
  // The place is somewhere from `start` to `end`, and each step halves that part.
  size_t start = 0;
  size_t end = list->count;
  while (start < end) {
    size_t middle = start + (end - start) / 2;
    if (list->numbers[middle] < number) {
      start = middle + 1;
    } else {
      end = middle;
    }
  }
  return start;
}

/** {@inheritdoc} */
void allocator_number_list_start(struct allocator_number_list *list) {
  list->numbers = NULL;
  list->count = 0;
  list->capacity = 0;
}

/** {@inheritdoc} */
int allocator_number_list_add(struct allocator_number_list *list, size_t number, const struct allocator *source) {
  int status = number_list_make_room(list, source);
  if (status != 0) {
    return 1;
  }
  list->numbers[list->count] = number;
  list->count++;
  return 0;
}

/** {@inheritdoc} */
int allocator_number_list_insert(struct allocator_number_list *list, size_t number, const struct allocator *source) {
  size_t place = number_list_find_place(list, number);
  if (place < list->count && list->numbers[place] == number) {
    return 0;
  }
  int status = number_list_make_room(list, source);
  if (status != 0) {
    return 1;
  }
  size_t moved_count = list->count - place;
  memmove(&list->numbers[place + 1], &list->numbers[place], moved_count * sizeof(*list->numbers));
  list->numbers[place] = number;
  list->count++;
  return 0;
}

/** {@inheritdoc} */
void allocator_number_list_free(struct allocator_number_list *list, const struct allocator *source) {
  if (list->numbers != NULL) {
    source->release(list->numbers, source->context);
  }
  allocator_number_list_start(list);
}
