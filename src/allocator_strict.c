#include <stdint.h>
#include <string.h>
#include "../include/allocator_size.h"
#include "../include/allocator_strict.h"
#include "block_table.h"
#include "complete_allocator.h"

/**
 * The bytes on each side of a block that nobody may change. It is a multiple of
 * the alignment, so a block is aligned as the source's own is.
 */
#define GUARD_SIZE (2 * _Alignof(max_align_t))

/**
 * What stands in every four bytes of a guard, of a new block and of a freed one.
 * No byte of a guard is 0, because the byte behind a text is what many programs
 * write too many. allocator_strict.h says why the other two are what they are.
 */
#define GUARD_PATTERN 0xFDFDFDFDU
#define NEW_PATTERN 0x7FFA5A5AU
#define FREED_PATTERN 0x7FFDDDDDU

/**
 * Fill bytes with a pattern.
 *
 * @param unsigned char *bytes
 *   The bytes.
 * @param size_t size
 *   Their number.
 * @param uint32_t pattern
 *   What stands in every four of them, in the byte order of this machine.
 */
static void fill(unsigned char *bytes, size_t size, uint32_t pattern) {
  unsigned char parts[sizeof(pattern)];
  memcpy(parts, &pattern, sizeof(parts));
  for (size_t i = 0; i < size; i++) {
    bytes[i] = parts[i % sizeof(parts)];
  }
}

/**
 * Tell whether bytes hold nothing but a pattern.
 *
 * @param const unsigned char *bytes
 *   The bytes.
 * @param size_t size
 *   Their number.
 * @param uint32_t pattern
 *   The pattern.
 *
 * @return int
 *   1 when each byte is as fill() left it; otherwise 0.
 */
static int is_filled(const unsigned char *bytes, size_t size, uint32_t pattern) {
  unsigned char parts[sizeof(pattern)];
  memcpy(parts, &pattern, sizeof(parts));
  for (size_t i = 0; i < size; i++) {
    if (bytes[i] != parts[i % sizeof(parts)]) {
      return 0;
    }
  }
  return 1;
}

/**
 * Count a mistake, and tell the program about it. The caller doesn't have the
 * lock, so the program's function may take its time.
 *
 * @param struct allocator_strict *strict
 *   The strict allocator.
 * @param enum allocator_mistake mistake
 *   What was found.
 * @param const struct allocator_block_record *record
 *   The block.
 */
static void tell(struct allocator_strict *strict, enum allocator_mistake mistake, const struct allocator_block_record *record) {
  allocator_block_table_lock(&strict->table);
  strict->mistake_count++;
  allocator_block_table_unlock(&strict->table);
  if (strict->report != NULL) {
    struct allocator_finding finding = {mistake, record->block, record->size, record->request_number};
    strict->report(&finding, strict->context);
  }
}

/**
 * Look at some bytes that nobody may change. When they were changed, tell it, and
 * repair them, so the same damage isn't told again.
 *
 * @param struct allocator_strict *strict
 *   The strict allocator.
 * @param const struct allocator_block_record *record
 *   The block that they belong to.
 * @param ptrdiff_t start
 *   Where they start, counted from the start of the block.
 * @param size_t size
 *   Their number.
 * @param uint32_t pattern
 *   What they have to hold.
 * @param enum allocator_mistake mistake
 *   What it is when they don't.
 */
static void check_bytes(struct allocator_strict *strict, const struct allocator_block_record *record, ptrdiff_t start, size_t size, uint32_t pattern, enum allocator_mistake mistake) {
  unsigned char *block = record->block;
  unsigned char *bytes = block + start;
  if (is_filled(bytes, size, pattern) == 0) {
    tell(strict, mistake, record);
    fill(bytes, size, pattern);
  }
}

/**
 * Look at the guards of a block, and at its own bytes when it was freed.
 *
 * @param struct allocator_strict *strict
 *   The strict allocator.
 * @param const struct allocator_block_record *record
 *   The block.
 */
static void check_block(struct allocator_strict *strict, const struct allocator_block_record *record) {
  check_bytes(strict, record, -(ptrdiff_t)GUARD_SIZE, GUARD_SIZE, GUARD_PATTERN, ALLOCATOR_WRITTEN_BEFORE);
  check_bytes(strict, record, (ptrdiff_t)record->size, GUARD_SIZE, GUARD_PATTERN, ALLOCATOR_WRITTEN_BEHIND);
  if (record->is_freed == 1) {
    check_bytes(strict, record, 0, record->size, FREED_PATTERN, ALLOCATOR_WRITTEN_AFTER_FREE);
  }
}

/**
 * Take the block out that is kept back for the longest time, when there are too
 * many bytes of them.
 *
 * @param struct allocator_strict *strict
 *   The strict allocator.
 * @param size_t most_bytes
 *   How many bytes may be kept back.
 * @param struct allocator_block_record *record
 *   Gets the block.
 *
 * @return int
 *   1 when a block was taken out; otherwise 0.
 */
static int take_oldest(struct allocator_strict *strict, size_t most_bytes, struct allocator_block_record *record) {
  int is_taken = 0;
  struct allocator_block_record *oldest = NULL;
  allocator_block_table_lock(&strict->table);
  if (strict->kept_bytes > most_bytes) {
    oldest = allocator_block_table_find(&strict->table, strict->first_freed);
  }
  if (oldest != NULL) {
    *record = allocator_block_table_take(&strict->table, oldest);
    strict->kept_bytes -= record->size + 2 * GUARD_SIZE;
    strict->first_freed = record->next_freed;
    is_taken = 1;
  }

  // The source can give this address again. Then it is another block.
  if (strict->first_freed == NULL) {
    strict->last_freed = NULL;
  }
  allocator_block_table_unlock(&strict->table);
  return is_taken;
}

/**
 * Give blocks that are kept back to the source, the oldest one first.
 *
 * @param struct allocator_strict *strict
 *   The strict allocator.
 * @param size_t most_bytes
 *   How many bytes of them may stay.
 */
static void give_back_oldest(struct allocator_strict *strict, size_t most_bytes) {
  struct allocator_block_record record;
  int is_taken = take_oldest(strict, most_bytes, &record);
  while (is_taken == 1) {
    check_block(strict, &record);
    unsigned char *block = record.block;
    strict->source.release(block - GUARD_SIZE, strict->source.context);
    allocator_block_table_give_back(&strict->table, &strict->source);
    is_taken = take_oldest(strict, most_bytes, &record);
  }
}

/**
 * Give a request its number.
 *
 * @param struct allocator_strict *strict
 *   The strict allocator.
 *
 * @return size_t
 *   The number.
 */
static size_t count_request(struct allocator_strict *strict) {
  allocator_block_table_lock(&strict->table);
  strict->request_count++;
  size_t request_number = strict->request_count;
  allocator_block_table_unlock(&strict->table);
  return request_number;
}

/**
 * Give a new block, filled, with its guards and its record.
 *
 * @param struct allocator_strict *strict
 *   The strict allocator.
 * @param size_t size
 *   The size in bytes.
 * @param size_t request_number
 *   The number of the request.
 *
 * @return void*
 *   The block, or NULL.
 */
static void *give_block(struct allocator_strict *strict, size_t size, size_t request_number) {
  size_t whole_size = allocator_size_add(size, 2 * GUARD_SIZE);
  if (whole_size == SIZE_MAX) {
    return NULL;
  }
  int reserve_status = allocator_block_table_reserve(&strict->table, &strict->source);
  if (reserve_status != 0) {
    return NULL;
  }
  unsigned char *whole_block = strict->source.allocate(whole_size, strict->source.context);
  if (whole_block == NULL) {
    allocator_block_table_give_back(&strict->table, &strict->source);
    return NULL;
  }
  unsigned char *block = whole_block + GUARD_SIZE;
  fill(whole_block, GUARD_SIZE, GUARD_PATTERN);
  fill(block, size, NEW_PATTERN);
  fill(block + size, GUARD_SIZE, GUARD_PATTERN);

  struct allocator_block_record record = {block, size, request_number, 0, NULL};
  allocator_block_table_lock(&strict->table);
  allocator_block_table_put(&strict->table, &record);
  allocator_block_table_unlock(&strict->table);
  return block;
}

/**
 * Look a block up that the program hands in, and tell it when it may not do so.
 *
 * @param struct allocator_strict *strict
 *   The strict allocator.
 * @param void *block
 *   The address.
 * @param int is_to_free
 *   1 when the program frees the block. Then it counts as freed from now on, also
 *   for another thread.
 * @param struct allocator_block_record *record
 *   Gets what is known of the block, as it was before.
 *
 * @return int
 *   1 when the block is in use; otherwise 0.
 */
static int find_block_in_use(struct allocator_strict *strict, void *block, int is_to_free, struct allocator_block_record *record) {
  struct allocator_block_record unknown_block = {block, 0, 0, 0, NULL};
  enum allocator_mistake mistake = ALLOCATOR_NO_MISTAKE;
  *record = unknown_block;
  allocator_block_table_lock(&strict->table);
  struct allocator_block_record *found = allocator_block_table_find(&strict->table, block);
  if (found == NULL) {
    mistake = ALLOCATOR_UNKNOWN_BLOCK;
  } else {
    *record = *found;
    if (found->is_freed == 1) {
      mistake = ALLOCATOR_USED_AFTER_FREE;
    } else {
      found->is_freed = is_to_free;
    }
  }
  allocator_block_table_unlock(&strict->table);
  if (mistake != ALLOCATOR_NO_MISTAKE) {
    tell(strict, mistake, record);
    return 0;
  }
  return 1;
}

/**
 * Put a freed block behind the others that are kept back.
 *
 * @param struct allocator_strict *strict
 *   The strict allocator.
 * @param const struct allocator_block_record *record
 *   The block.
 */
static void keep_back(struct allocator_strict *strict, const struct allocator_block_record *record) {
  struct allocator_block_record *last_record = NULL;
  allocator_block_table_lock(&strict->table);
  if (strict->last_freed != NULL) {
    last_record = allocator_block_table_find(&strict->table, strict->last_freed);
  }
  if (last_record == NULL) {
    strict->first_freed = record->block;
  } else {
    last_record->next_freed = record->block;
  }
  strict->last_freed = record->block;
  strict->kept_bytes += record->size + 2 * GUARD_SIZE;
  allocator_block_table_unlock(&strict->table);
}

/**
 * Free a block: look at its guards, fill it, and keep it back.
 *
 * @param void *block
 *   The block.
 * @param void *context
 *   The strict allocator.
 */
static void free_strictly(void *block, void *context) {
  struct allocator_strict *strict = context;
  struct allocator_block_record record;
  int is_in_use = find_block_in_use(strict, block, 1, &record);
  if (is_in_use == 0) {
    return;
  }
  check_block(strict, &record);
  fill(block, record.size, FREED_PATTERN);
  keep_back(strict, &record);
  give_back_oldest(strict, strict->kept_size);
}

/**
 * Allocate a block that holds no sensible value.
 *
 * @param size_t size
 *   The size in bytes.
 * @param void *context
 *   The strict allocator.
 *
 * @return void*
 *   The block, or NULL.
 */
static void *allocate_strictly(size_t size, void *context) {
  struct allocator_strict *strict = context;
  size_t request_number = count_request(strict);
  return give_block(strict, size, request_number);
}

/**
 * Give a block another size, always at another address.
 *
 * @param void *block
 *   The block.
 * @param size_t size
 *   The new size in bytes.
 * @param void *context
 *   The strict allocator.
 *
 * @return void*
 *   The new block, or NULL, and then the old one is as it was.
 */
static void *resize_strictly(void *block, size_t size, void *context) {
  struct allocator_strict *strict = context;
  size_t request_number = count_request(strict);
  struct allocator_block_record record;
  int is_in_use = find_block_in_use(strict, block, 0, &record);
  if (is_in_use == 0) {
    return NULL;
  }
  void *new_block = give_block(strict, size, request_number);
  if (new_block == NULL) {
    return NULL;
  }
  size_t copied_size = size;
  if (record.size < size) {
    copied_size = record.size;
  }
  memcpy(new_block, block, copied_size);
  free_strictly(block, strict);
  return new_block;
}

/** {@inheritdoc} */
int allocator_strict_start(struct allocator_strict *strict, const struct allocator *source, size_t kept_size, allocator_report report, void *context) {
  const struct allocator *chosen_source = allocator_source_or_default(source);
  if (strict == NULL || chosen_source == NULL) {
    return 1;
  }
  strict->source = *chosen_source;
  strict->report = report;
  strict->context = context;
  allocator_block_table_start(&strict->table);
  strict->kept_size = kept_size;
  strict->kept_bytes = 0;
  strict->first_freed = NULL;
  strict->last_freed = NULL;
  strict->request_count = 0;
  strict->mistake_count = 0;
  return 0;
}

/** {@inheritdoc} */
struct allocator allocator_strict_functions(struct allocator_strict *strict) {
  struct allocator functions = {allocate_strictly, resize_strictly, free_strictly, strict};
  return functions;
}

/** {@inheritdoc} */
size_t allocator_strict_check(struct allocator_strict *strict) {
  for (size_t i = 0; i < strict->table.capacity; i++) {
    const struct allocator_block_record *record = &strict->table.records[i];
    if (record->block != NULL) {
      check_block(strict, record);
    }
  }
  return strict->mistake_count;
}

/** {@inheritdoc} */
size_t allocator_strict_finish(struct allocator_strict *strict) {
  // Its return is the count in strict->mistake_count, which this function reads again below.
  (void)allocator_strict_check(strict);
  give_back_oldest(strict, 0);

  // What is left now was never freed.
  for (size_t i = 0; i < strict->table.capacity; i++) {
    const struct allocator_block_record *record = &strict->table.records[i];
    if (record->block != NULL) {
      tell(strict, ALLOCATOR_BLOCK_LEFT, record);
    }
  }
  return strict->mistake_count;
}
