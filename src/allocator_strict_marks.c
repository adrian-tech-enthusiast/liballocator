/*
  +----------------------------------------------------------------------+
  | Copyright 2026 Adrián Morelos                                        |
  +----------------------------------------------------------------------+
  | This source file is subject to the Apache License 2.0 that is        |
  | bundled with this package in the file LICENSE, and is available      |
  | through the World Wide Web at                                        |
  | <https://www.apache.org/licenses/LICENSE-2.0>.                       |
  |                                                                      |
  | SPDX-License-Identifier: Apache-2.0                                  |
  +----------------------------------------------------------------------+
  | Author: Adrián Morelos <https://github.com/adrian-tech-enthusiast>   |
  +----------------------------------------------------------------------+
*/

/**
 * @file allocator_strict_marks.c
 * @brief What stands in and around the blocks of the strict allocator: it fills them, looks whether
 *   the program has changed what it may not change, and tells it.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "../include/allocator_size.h"
#include "../include/allocator_strict.h"
#include "allocator_strict_marks.h"
#include "block_table.h"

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

/** {@inheritdoc} */
size_t allocator_internal_strict_whole_size(size_t size) {
  return allocator_size_add(size, 2 * GUARD_SIZE);
}

/** {@inheritdoc} */
unsigned char* allocator_internal_strict_fill_new(unsigned char *whole_block, size_t size) {
  unsigned char *block = whole_block + GUARD_SIZE;
  fill_bytes(whole_block, GUARD_SIZE, GUARD_PATTERN);
  fill_bytes(block, size, NEW_PATTERN);
  fill_bytes(block + size, GUARD_SIZE, GUARD_PATTERN);
  return block;
}

/** {@inheritdoc} */
void allocator_internal_strict_fill_freed(void *block, size_t size) {
  fill_bytes(block, size, FREED_PATTERN);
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
 * @return bool
 *   True when each byte is as fill_bytes() left it.
 */
static bool is_filled(const unsigned char *bytes, size_t size, uint32_t pattern) {
  unsigned char parts[sizeof(pattern)];
  memcpy(parts, &pattern, sizeof(parts));
  for (size_t i = 0; i < size; i++) {
    if (bytes[i] != parts[i % sizeof(parts)]) {
      return false;
    }
  }
  return true;
}

/** {@inheritdoc} */
void allocator_internal_strict_tell(struct allocator_strict *strict, enum allocator_mistake mistake, const struct allocator_block_record *record) {
  allocator_internal_block_table_lock(&strict->table);
  strict->mistake_count++;
  allocator_internal_block_table_unlock(&strict->table);
  if (strict->report != NULL) {
    struct allocator_finding finding = {.mistake = mistake, .block = record->block, .size = record->size, .request_number = record->request_number};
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
static void check_area(struct allocator_strict *strict, const struct allocator_block_record *record, const struct strict_area *area) {
  unsigned char *block = record->block;
  unsigned char *bytes = block + area->start;
  if (is_filled(bytes, area->size, area->pattern)) {
    return;
  }
  allocator_internal_strict_tell(strict, area->mistake, record);
  fill_bytes(bytes, area->size, area->pattern);
}

/** {@inheritdoc} */
void allocator_internal_strict_check_block(struct allocator_strict *strict, const struct allocator_block_record *record) {
  struct strict_area guard_before = {.start = -(ptrdiff_t)GUARD_SIZE, .size = GUARD_SIZE, .pattern = GUARD_PATTERN, .mistake = ALLOCATOR_WRITTEN_BEFORE};
  struct strict_area guard_behind = {.start = (ptrdiff_t)record->size, .size = GUARD_SIZE, .pattern = GUARD_PATTERN, .mistake = ALLOCATOR_WRITTEN_BEHIND};
  struct strict_area freed_bytes = {.start = 0, .size = record->size, .pattern = FREED_PATTERN, .mistake = ALLOCATOR_WRITTEN_AFTER_FREE};
  check_area(strict, record, &guard_before);
  check_area(strict, record, &guard_behind);
  if (record->is_freed) {
    check_area(strict, record, &freed_bytes);
  }
}
