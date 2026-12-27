/**
 * @file allocator_strict.c
 * @brief An allocator that fills, guards and moves every block, and tells what a program
 * did wrong with it.
 */

#include <stdint.h>
#include <string.h>
#include "../include/allocator_size.h"
#include "../include/allocator_strict.h"
#include "alignment.h"
#include "block_table.h"
#include "complete_allocator.h"

/**
 * The bytes on each side of a block that nobody may change. It is a multiple of
 * the alignment, so a block is aligned as the source's own is.
 */
#define GUARD_SIZE (2 * ALLOCATOR_ALIGNMENT)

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
static void fill_bytes(unsigned char *bytes, size_t size, uint32_t pattern) {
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
 *   1 when each byte is as fill_bytes() left it; otherwise 0.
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
static void allocator_strict_tell(struct allocator_strict *strict, enum allocator_mistake mistake, const struct allocator_block_record *record) {
  allocator_block_table_lock(&strict->table);
  strict->mistake_count++;
  allocator_block_table_unlock(&strict->table);
  if (strict->report != NULL) {
    struct allocator_finding finding = {mistake, record->block, record->size, record->request_number};
    strict->report(&finding, strict->context);
  }
}

/**
 * Some bytes of a block that nobody may change.
 */
struct strict_area {

  /**
   * Where they start, counted from the start of the block.
   *
   * @var ptrdiff_t start.
   */
  ptrdiff_t start;

  /**
   * Their number.
   *
   * @var size_t size.
   */
  size_t size;

  /**
   * What they have to hold.
   *
   * @var uint32_t pattern.
   */
  uint32_t pattern;

  /**
   * What it is when they don't.
   *
   * @var enum allocator_mistake mistake.
   */
  enum allocator_mistake mistake;
};

/**
 * Look at an area of a block. When it was changed, tell it, and repair it, so the same
 * damage isn't told again.
 *
 * @param struct allocator_strict *strict
 *   The strict allocator.
 * @param const struct allocator_block_record *record
 *   The block.
 * @param const struct strict_area *area
 *   The area.
 */
static void allocator_strict_check_area(struct allocator_strict *strict, const struct allocator_block_record *record, const struct strict_area *area) {
  unsigned char *block = record->block;
  unsigned char *bytes = block + area->start;
  if (is_filled(bytes, area->size, area->pattern)) {
    return;
  }
  allocator_strict_tell(strict, area->mistake, record);
  fill_bytes(bytes, area->size, area->pattern);
}

/**
 * Look at the guards of a block, and at its own bytes when it was freed.
 *
 * @param struct allocator_strict *strict
 *   The strict allocator.
 * @param const struct allocator_block_record *record
 *   The block.
 */
static void allocator_strict_check_block(struct allocator_strict *strict, const struct allocator_block_record *record) {
  struct strict_area guard_before = {-(ptrdiff_t)GUARD_SIZE, GUARD_SIZE, GUARD_PATTERN, ALLOCATOR_WRITTEN_BEFORE};
  struct strict_area guard_behind = {(ptrdiff_t)record->size, GUARD_SIZE, GUARD_PATTERN, ALLOCATOR_WRITTEN_BEHIND};
  struct strict_area freed_bytes = {0, record->size, FREED_PATTERN, ALLOCATOR_WRITTEN_AFTER_FREE};
  allocator_strict_check_area(strict, record, &guard_before);
  allocator_strict_check_area(strict, record, &guard_behind);
  if (record->is_freed != 0) {
    allocator_strict_check_area(strict, record, &freed_bytes);
  }
}

/**
 * Give how many bytes of the source a block takes, with its guards.
 *
 * @param size_t size
 *   The size of the block in bytes.
 *
 * @return size_t
 *   The number of bytes; SIZE_MAX when it doesn't fit.
 */
static size_t whole_size_of(size_t size) {
  return allocator_size_add(size, 2 * GUARD_SIZE);
}

/**
 * Take the block out that is kept back for the longest time. The caller has the lock,
 * and there is one.
 *
 * @param struct allocator_strict *strict
 *   The strict allocator.
 *
 * @return struct allocator_block_record
 *   The block.
 */
static struct allocator_block_record allocator_strict_take_oldest(struct allocator_strict *strict) {
  struct allocator_block_record *found = allocator_block_table_find(&strict->table, strict->first_freed);
  struct allocator_block_record oldest = allocator_block_table_take(&strict->table, found);
  strict->kept_bytes -= whole_size_of(oldest.size);
  strict->first_freed = oldest.next_freed;

  // The source can give this address again. Then it is another block.
  if (strict->first_freed == NULL) {
    strict->last_freed = NULL;
  }
  return oldest;
}

/**
 * Take a block out of those that are kept back, when they have too many bytes.
 *
 * @param struct allocator_strict *strict
 *   The strict allocator.
 * @param size_t most_bytes
 *   How many bytes may be kept back.
 *
 * @return struct allocator_block_record
 *   The oldest one. Its block is NULL when there aren't too many bytes.
 */
static struct allocator_block_record allocator_strict_take_above(struct allocator_strict *strict, size_t most_bytes) {
  struct allocator_block_record record = {.block = NULL};
  allocator_block_table_lock(&strict->table);
  if (strict->kept_bytes > most_bytes) {
    record = allocator_strict_take_oldest(strict);
  }
  allocator_block_table_unlock(&strict->table);
  return record;
}

/**
 * Look at a freed block for the last time, and give it to the source.
 *
 * @param struct allocator_strict *strict
 *   The strict allocator.
 * @param const struct allocator_block_record *record
 *   The block, which is no longer in the table.
 */
static void allocator_strict_give_back(struct allocator_strict *strict, const struct allocator_block_record *record) {
  allocator_strict_check_block(strict, record);
  unsigned char *block = record->block;
  strict->source.release(block - GUARD_SIZE, strict->source.context);
  allocator_block_table_give_back(&strict->table, &strict->source);
}

/**
 * Give blocks that are kept back to the source, the oldest one first.
 *
 * @param struct allocator_strict *strict
 *   The strict allocator.
 * @param size_t most_bytes
 *   How many bytes of them may stay.
 */
static void allocator_strict_give_back_above(struct allocator_strict *strict, size_t most_bytes) {
  struct allocator_block_record record = allocator_strict_take_above(strict, most_bytes);
  while (record.block != NULL) {
    allocator_strict_give_back(strict, &record);
    record = allocator_strict_take_above(strict, most_bytes);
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
static size_t allocator_strict_count_request(struct allocator_strict *strict) {
  allocator_block_table_lock(&strict->table);
  strict->request_count++;
  size_t request_number = strict->request_count;
  allocator_block_table_unlock(&strict->table);
  return request_number;
}

/**
 * Get memory for a block and its two guards.
 *
 * @param struct allocator_strict *strict
 *   The strict allocator.
 * @param size_t size
 *   The size of the block in bytes.
 *
 * @return unsigned char*
 *   The memory, which starts with the first guard; NULL when there is none.
 */
static unsigned char *allocator_strict_get_whole_block(struct allocator_strict *strict, size_t size) {
  size_t whole_size = whole_size_of(size);
  if (whole_size == SIZE_MAX) {
    return NULL;
  }
  return allocator_block_table_get_block(&strict->table, &strict->source, &strict->source, whole_size);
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
static void *allocator_strict_give_block(struct allocator_strict *strict, size_t size, size_t request_number) {
  unsigned char *whole_block = allocator_strict_get_whole_block(strict, size);
  if (whole_block == NULL) {
    return NULL;
  }
  unsigned char *block = whole_block + GUARD_SIZE;
  fill_bytes(whole_block, GUARD_SIZE, GUARD_PATTERN);
  fill_bytes(block, size, NEW_PATTERN);
  fill_bytes(block + size, GUARD_SIZE, GUARD_PATTERN);

  struct allocator_block_record record = {.block = block, .size = size, .request_number = request_number};
  allocator_block_table_lock(&strict->table);
  allocator_block_table_put(&strict->table, &record);
  allocator_block_table_unlock(&strict->table);
  return block;
}

/**
 * Read what is known of a block that the program hands in. The caller has the lock.
 *
 * @param const struct allocator_strict *strict
 *   The strict allocator.
 * @param void *block
 *   The address.
 * @param struct allocator_block_record *record
 *   Gets it. For an unknown block, it has only the address.
 *
 * @return enum allocator_mistake
 *   Why the program may not use the block; ALLOCATOR_NO_MISTAKE when it may.
 */
static enum allocator_mistake allocator_strict_read_record(const struct allocator_strict *strict, void *block, struct allocator_block_record *record) {
  const struct allocator_block_record *found = allocator_block_table_find(&strict->table, block);
  if (found == NULL) {
    *record = (struct allocator_block_record){.block = block};
    return ALLOCATOR_UNKNOWN_BLOCK;
  }
  *record = *found;
  return (found->is_freed != 0) ? ALLOCATOR_USED_AFTER_FREE : ALLOCATOR_NO_MISTAKE;
}

/**
 * Refuse a block that the program may not use, and tell why.
 *
 * @param struct allocator_strict *strict
 *   The strict allocator.
 * @param enum allocator_mistake mistake
 *   The mistake, or ALLOCATOR_NO_MISTAKE.
 * @param const struct allocator_block_record *record
 *   The block.
 *
 * @return int
 *   1 when it is refused; otherwise 0.
 */
static int allocator_strict_refuse(struct allocator_strict *strict, enum allocator_mistake mistake, const struct allocator_block_record *record) {
  if (mistake == ALLOCATOR_NO_MISTAKE) {
    return 0;
  }
  allocator_strict_tell(strict, mistake, record);
  return 1;
}

/**
 * Look a block up that the program wants to resize.
 *
 * @param struct allocator_strict *strict
 *   The strict allocator.
 * @param void *block
 *   The address.
 * @param struct allocator_block_record *record
 *   Gets what is known of the block.
 *
 * @return int
 *   0 when the block is in use; 1 when it isn't, and then the program was told.
 */
static int allocator_strict_look_up(struct allocator_strict *strict, void *block, struct allocator_block_record *record) {
  allocator_block_table_lock(&strict->table);
  enum allocator_mistake mistake = allocator_strict_read_record(strict, block, record);
  allocator_block_table_unlock(&strict->table);
  return allocator_strict_refuse(strict, mistake, record);
}

/**
 * Look a block up that the program frees. It counts as freed from now on, also for
 * another thread.
 *
 * @param struct allocator_strict *strict
 *   The strict allocator.
 * @param void *block
 *   The address.
 * @param struct allocator_block_record *record
 *   Gets what is known of the block, as it was before.
 *
 * @return int
 *   0 when the block was in use; 1 when it wasn't, and then the program was told.
 */
static int allocator_strict_mark_freed(struct allocator_strict *strict, void *block, struct allocator_block_record *record) {
  allocator_block_table_lock(&strict->table);
  enum allocator_mistake mistake = allocator_strict_read_record(strict, block, record);
  if (mistake == ALLOCATOR_NO_MISTAKE) {
    struct allocator_block_record *found = allocator_block_table_find(&strict->table, block);
    found->is_freed = 1;
  }
  allocator_block_table_unlock(&strict->table);
  return allocator_strict_refuse(strict, mistake, record);
}

/**
 * Put a freed block behind the others that are kept back.
 *
 * @param struct allocator_strict *strict
 *   The strict allocator.
 * @param const struct allocator_block_record *record
 *   The block.
 */
static void allocator_strict_keep_back(struct allocator_strict *strict, const struct allocator_block_record *record) {
  allocator_block_table_lock(&strict->table);
  if (strict->last_freed == NULL) {
    strict->first_freed = record->block;
  } else {
    struct allocator_block_record *last_record = allocator_block_table_find(&strict->table, strict->last_freed);
    last_record->next_freed = record->block;
  }
  strict->last_freed = record->block;
  strict->kept_bytes += whole_size_of(record->size);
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
  int status = allocator_strict_mark_freed(strict, block, &record);
  if (status != 0) {
    return;
  }
  allocator_strict_check_block(strict, &record);
  fill_bytes(block, record.size, FREED_PATTERN);
  allocator_strict_keep_back(strict, &record);
  allocator_strict_give_back_above(strict, strict->kept_size);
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
  size_t request_number = allocator_strict_count_request(strict);
  return allocator_strict_give_block(strict, size, request_number);
}

/**
 * Give the smaller one of two sizes.
 *
 * @param size_t first
 *   The one size.
 * @param size_t second
 *   The other size.
 *
 * @return size_t
 *   The smaller one.
 */
static size_t smaller_size(size_t first, size_t second) {
  return (first < second) ? first : second;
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
  size_t request_number = allocator_strict_count_request(strict);
  struct allocator_block_record record;
  int status = allocator_strict_look_up(strict, block, &record);
  if (status != 0) {
    return NULL;
  }
  void *new_block = allocator_strict_give_block(strict, size, request_number);
  if (new_block == NULL) {
    return NULL;
  }
  size_t copied_size = smaller_size(record.size, size);
  memcpy(new_block, block, copied_size);
  free_strictly(block, strict);
  return new_block;
}

/** {@inheritdoc} */
int allocator_strict_start(struct allocator_strict *strict, const struct allocator *source, size_t kept_size) {
  struct allocator own_functions = allocator_strict_functions(strict);
  const struct allocator *chosen_source = allocator_source_or_default(source, &own_functions);
  if (strict == NULL || chosen_source == NULL) {
    return 1;
  }
  strict->source = *chosen_source;
  strict->report = NULL;
  strict->context = NULL;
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
void allocator_strict_set_report(struct allocator_strict *strict, allocator_report report, void *context) {
  if (strict == NULL) {
    return;
  }
  strict->report = report;
  strict->context = context;
}

/** {@inheritdoc} */
struct allocator allocator_strict_functions(struct allocator_strict *strict) {
  if (strict == NULL) {
    return allocator_without_functions();
  }
  struct allocator functions = {allocate_strictly, resize_strictly, free_strictly, strict};
  return functions;
}

/** {@inheritdoc} */
size_t allocator_strict_check(struct allocator_strict *strict) {
  if (strict == NULL) {
    return SIZE_MAX;
  }
  for (size_t i = 0; i < strict->table.capacity; i++) {
    const struct allocator_block_record *record = &strict->table.records[i];
    if (record->block != NULL) {
      allocator_strict_check_block(strict, record);
    }
  }
  return strict->mistake_count;
}

/**
 * Tell every block that is in the table, unless an earlier call told it.
 *
 * @param struct allocator_strict *strict
 *   The strict allocator, which keeps no freed block back any more.
 */
static void allocator_strict_tell_left_blocks(struct allocator_strict *strict) {
  for (size_t i = 0; i < strict->table.capacity; i++) {
    struct allocator_block_record *record = &strict->table.records[i];
    if (record->block != NULL && record->is_told == 0) {
      record->is_told = 1;
      allocator_strict_tell(strict, ALLOCATOR_BLOCK_LEFT, record);
    }
  }
}

/** {@inheritdoc} */
size_t allocator_strict_finish(struct allocator_strict *strict) {
  if (strict == NULL) {
    return SIZE_MAX;
  }

  // Its return is the count in strict->mistake_count, which this function reads again below.
  (void)allocator_strict_check(strict);
  allocator_strict_give_back_above(strict, 0);
  allocator_strict_tell_left_blocks(strict);
  return strict->mistake_count;
}
