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
 * @file allocator_strict.h
 * @brief An allocator for tests, as unkind as the C standard allows.
 *
 * Most mistakes with memory stay hidden, because malloc() is kind: a block that
 * grows often stays where it is, a freed block often keeps its bytes, and a new
 * one is often full of zeros. This allocator stands before another one, its
 * source, and does the opposite:
 *
 * - Each new size moves the block. The old one is freed.
 * - A new block is filled with 0x7FFA5A5A in every four bytes, and a freed one
 *   with 0x7FFDDDDD. Both are "not a number" as a float and as a double, a very
 *   large int, and no valid address on a 64-bit PC.
 * - A freed block is kept back for a while. When it goes, its bytes have to be
 *   as they were.
 * - Each block has a guard on both sides, which nobody may change.
 *
 * What it finds, it tells a function of the program. The library prints nothing. A
 * wrong call does nothing else: a block that was freed already, or that it doesn't know,
 * isn't freed, and another size for it gives NULL.
 *
 * Reading an old, a freed or an unset value can't be told: the value is wrong, and
 * the test has to notice.
 *
 * - It hides unset bytes from Valgrind, and a byte too many from
 *   AddressSanitizer, because it fills and guards the blocks itself. Run the tests
 *   without it too, under these tools.
 * - It needs more memory: two guards for each block, a table of all blocks, the
 *   blocks that are kept back, and two blocks at once for a new size. So it can
 *   refuse a request that the source alone would grant.
 * - Several threads may use it at once. The exceptions are the two functions that
 *   look at all blocks.
 * - What NULL and SIZE_MAX mean stands in allocator_type.h, for all headers.
 *
 * @see https://www.iso.org/standard/57853.html
 *   ISO/IEC 9899:2011, "Programming languages - C", 2011. Sections 7.22.3.3 to
 *   7.22.3.5 say what free(), malloc() and realloc() may do, and what a program
 *   may not do.
 */

#ifndef ALLOCATOR_STRICT_H
#define ALLOCATOR_STRICT_H

#include <stddef.h>
#include "allocator_block_table.h"
#include "allocator_status_codes.h"
#include "allocator_type.h"

/**
 * What a program did wrong.
 */
enum allocator_mistake {

  /**
   * Nothing. No finding has it.
   */
  ALLOCATOR_NO_MISTAKE = 0,

  /**
   * It wrote before the start of a block.
   */
  ALLOCATOR_WRITTEN_BEFORE = 1,

  /**
   * It wrote behind the end of a block.
   */
  ALLOCATOR_WRITTEN_BEHIND = 2,

  /**
   * It wrote into a block that it had freed, or through a pointer from before a
   * new size.
   */
  ALLOCATOR_WRITTEN_AFTER_FREE = 3,

  /**
   * It freed a block twice, or asked for another size after it had freed it.
   */
  ALLOCATOR_USED_AFTER_FREE = 4,

  /**
   * It freed or resized an address that this allocator never gave, such as one
   * inside a block. A freed block that is no longer kept back is unknown too.
   */
  ALLOCATOR_UNKNOWN_BLOCK = 5,

  /**
   * It never freed a block.
   */
  ALLOCATOR_BLOCK_LEFT = 6,
};

/**
 * One mistake that was found.
 */
struct allocator_finding {

  /**
   * What it is.
   *
   * @var enum allocator_mistake mistake.
   */
  enum allocator_mistake mistake;

  /**
   * The address of the block.
   *
   * @var const void *block.
   */
  const void *block;

  /**
   * Its size in bytes, as the program asked for it. 0 for an unknown block.
   *
   * @var size_t size.
   */
  size_t size;

  /**
   * The request that gave the block, counted from 1, or 0 for an unknown block.
   * Each call for a new block or another size is a request, also when it fails. In
   * a program with one thread, the number is the same in every run. So a debugger
   * can stop there.
   *
   * @var size_t request_number.
   */
  size_t request_number;
};

/**
 * Gets each finding, at the moment when it is found. With several threads, two
 * calls can come at the same time. It must not call the functions of this library.
 */
typedef void (*allocator_report_function)(const struct allocator_finding *finding, void *context);

/**
 * A strict allocator. The program declares one, and it has to stay as long as the
 * program uses memory. Its fields are for the library only.
 */
struct allocator_strict {

  /**
   * Where the blocks come from.
   *
   * @var struct allocator source.
   */
  struct allocator source;

  /**
   * Gets each finding, or NULL.
   *
   * @var allocator_report_function report.
   */
  allocator_report_function report;

  /**
   * Handed to it as it is.
   *
   * @var void *context.
   */
  void *context;

  /**
   * All blocks, also those that are kept back. Its lock guards the fields below,
   * too.
   *
   * @var struct allocator_block_table table.
   */
  struct allocator_block_table table;

  /**
   * The most bytes to keep back.
   *
   * @var size_t kept_size.
   */
  size_t kept_size;

  /**
   * The bytes that are kept back now, with the guards.
   *
   * @var size_t kept_bytes.
   */
  size_t kept_bytes;

  /**
   * The block that is kept back for the longest time, or NULL.
   *
   * @var void *first_freed.
   */
  void *first_freed;

  /**
   * The block that was freed last, or NULL.
   *
   * @var void *last_freed.
   */
  void *last_freed;

  /**
   * The requests so far.
   *
   * @var size_t request_count.
   */
  size_t request_count;

  /**
   * The mistakes so far.
   *
   * @var size_t mistake_count.
   */
  size_t mistake_count;
};

/**
 * Start a strict allocator, without a block and without a mistake. It counts what it
 * finds, and allocator_strict_set_report() lets it also tell.
 *
 * Start it once. After a second start it knows none of its blocks any more: the memory of
 * its table is lost, and each block from before is an unknown one.
 *
 * @param struct allocator_strict *strict
 *   The strict allocator.
 * @param size_t kept_size
 *   How many bytes of freed blocks are kept back at most, with their guards. The
 *   more there are, the later a write into a freed block is still found. With 0, a
 *   freed block goes back to the source at once.
 * @param const struct allocator *source
 *   Where the blocks come from, which is copied and was started before. NULL stands for
 *   malloc(). The strict allocator's own functions are refused: it would ask itself
 *   without end. So would two allocators that get each other's functions, and that isn't
 *   noticed.
 *
 * @return enum allocator_status
 *   ALLOCATOR_OK when it is started. ALLOCATOR_BAD_ARGUMENT when the strict allocator is NULL, when
 *   the source lacks a function or is the strict allocator itself, or when it is NULL in a build
 *   without malloc().
 */
enum allocator_status allocator_strict_start(struct allocator_strict *strict, size_t kept_size, const struct allocator *source);

/**
 * Start a strict allocator in front of malloc(), and set it as the allocator of the program. It is
 * the first thing that a test does, because allocator_set() has to come before the first block.
 *
 * @param struct allocator_strict *strict
 *   The strict allocator.
 * @param size_t kept_size
 *   How many bytes of freed blocks are kept back at most, as for allocator_strict_start().
 *
 * @return enum allocator_status
 *   ALLOCATOR_OK when every block of the program goes through it from now on. ALLOCATOR_TOO_LATE
 *   when an allocator is set or a block was asked for already. ALLOCATOR_BAD_ARGUMENT when the
 *   strict allocator is NULL, or in a build without malloc().
 */
enum allocator_status allocator_strict_install(struct allocator_strict *strict, size_t kept_size);

/**
 * Set the function that gets each finding. Call it before the first block, so that no
 * finding comes too early.
 *
 * @param struct allocator_strict *strict
 *   The strict allocator, which was started.
 * @param allocator_report_function report
 *   The function. NULL: the mistakes are only counted.
 * @param void *context
 *   Handed to it as it is.
 */
void allocator_strict_set_report(struct allocator_strict *strict, allocator_report_function report, void *context);

/**
 * Give a strict allocator as an allocator, for allocator_set() or as the source of another one.
 *
 * @param struct allocator_strict *strict
 *   The strict allocator, which was started.
 *
 * @return struct allocator
 *   The allocator.
 */
struct allocator allocator_strict_functions(struct allocator_strict *strict);

/**
 * Look at the guards of every block, and at the bytes of those that are kept back.
 * Without this call, a block is looked at when it is freed, when it gets another
 * size, and when it goes back to the source. So it helps to find the place where
 * something was written.
 *
 * No other thread may use the strict allocator during the call. The findings come
 * in any order. Each damage is told once.
 *
 * @param struct allocator_strict *strict
 *   The strict allocator.
 *
 * @return size_t
 *   The number of mistakes since the start.
 */
size_t allocator_strict_check(struct allocator_strict *strict);

/**
 * Look at every block for the last time, tell which ones the program never freed,
 * and give those that are kept back to the source. A block that was never freed
 * stays usable, and can still be freed. It is told and counted once, also when this
 * function is called after each group of tests. When it got another size since the last
 * call, it is told again, because each new size is a new block.
 *
 * No other thread may use the strict allocator during the call. The findings come
 * in any order.
 *
 * @param struct allocator_strict *strict
 *   The strict allocator.
 *
 * @return size_t
 *   The number of mistakes since the start, each block that is left among them.
 */
size_t allocator_strict_finish(struct allocator_strict *strict);

#endif // ALLOCATOR_STRICT_H
