#include <stdint.h>
#include <string.h>
#include "../include/allocator_size.h"
#include "number_list.h"

/**
 * How many numbers the first memory of a list has room for.
 */
#define FIRST_CAPACITY 64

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
static int make_room(struct allocator_number_list *list, const struct allocator *source) {
  if (list->count < list->capacity) {
    return 0;
  }
  size_t capacity = FIRST_CAPACITY;
  if (list->capacity > 0) {
    capacity = allocator_size_multiply(list->capacity, 2);
  }
  size_t size = allocator_size_multiply(capacity, sizeof(*list->numbers));
  if (size == SIZE_MAX) {
    return 1;
  }
  size_t *numbers = NULL;
  if (list->numbers == NULL) {
    numbers = source->allocate(size, source->context);
  } else {
    numbers = source->resize(list->numbers, size, source->context);
  }
  if (numbers == NULL) {
    return 1;
  }
  list->numbers = numbers;
  list->capacity = capacity;
  return 0;
}

/** {@inheritdoc} */
void allocator_number_list_start(struct allocator_number_list *list) {
  list->numbers = NULL;
  list->count = 0;
  list->capacity = 0;
}

/** {@inheritdoc} */
int allocator_number_list_add(struct allocator_number_list *list, size_t number, const struct allocator *source) {
  int status = make_room(list, source);
  if (status == 0) {
    list->numbers[list->count] = number;
    list->count++;
  }
  return status;
}

/** {@inheritdoc} */
int allocator_number_list_insert(struct allocator_number_list *list, size_t number, const struct allocator *source) {
  // Its place is somewhere from `start` to `end`, and each step halves that part.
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
  if (start < list->count && list->numbers[start] == number) {
    return 0;
  }
  int status = make_room(list, source);
  if (status != 0) {
    return status;
  }
  memmove(&list->numbers[start + 1], &list->numbers[start], (list->count - start) * sizeof(*list->numbers));
  list->numbers[start] = number;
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
