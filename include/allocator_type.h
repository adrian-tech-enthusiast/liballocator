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
 * @file allocator_type.h
 * @brief The types that several headers share, and the rules that all of them keep.
 *
 * An allocator is three functions and what they get. Most allocators of this library stand in front
 * of another one, their source: they count, check or refuse a request, and hand it on. So a program
 * can put them in front of each other, and malloc() stands at the end.
 *
 * Each header that needs this one includes it. A program doesn't include it itself, but
 * for allocator_set() it includes allocator.h: the counter, the arena, the pool, the
 * strict and the stress allocator leave that to the program, because for gcc's analyzer
 * another header takes its place.
 *
 * Whatever allocator of this library a program takes, it gets the same answers:
 *
 * - **A status is 0 or 1.** 0: it is done. 1: it is refused, and nothing changes.
 * - **SIZE_MAX stands for a number that isn't there,** such as the bytes in use of a
 *   counter that doesn't measure. 0 would look like a result.
 * - **NULL in place of the allocator** changes nothing. A status is 1, a number is
 *   SIZE_MAX, and the functions for allocator_set() are all NULL, so allocator_set()
 *   refuses them, and so does each start function that gets them as its source.
 */

#ifndef ALLOCATOR_TYPE_H
#define ALLOCATOR_TYPE_H

#include <stddef.h>

/**
 * Where the blocks come from: three functions, and what they get.
 *
 * A program that brings its own fills one of these, and gives it to
 * allocator_set(). The functions must be safe with threads when the program has
 * several, and must not call the functions of this library.
 */
struct allocator {

  /**
   * Gives a block, aligned like one of malloc(), or NULL. The size in bytes is
   * never 0.
   *
   * @var void* (*allocate)(size_t size, void *context).
   */
  void* (*allocate)(size_t size, void *context);

  /**
   * Gives a block another size, as realloc() does: it may move, and keeps the
   * bytes that fit into both sizes. When it gives NULL, the old block is as it
   * was. The block is never NULL, and the size in bytes never 0.
   *
   * @var void* (*resize)(void *block, size_t size, void *context).
   */
  void* (*resize)(void *block, size_t size, void *context);

  /**
   * Frees a block. It is never NULL.
   *
   * The name isn't "free": C lets free() be a macro, and a tool that looks for
   * leaks can make it one. A call of a field with that name wouldn't compile.
   *
   * @var void (*release)(void *block, void *context).
   */
  void (*release)(void *block, void *context);

  /**
   * Handed to each of the three as it is.
   *
   * @var void *context.
   */
  void *context;
};

/**
 * What a job says about itself.
 */
enum allocator_job_result {

  /**
   * It did its work, and its result is right.
   */
  ALLOCATOR_JOB_DONE = 0,

  /**
   * It noticed that there was no memory, and freed what it had.
   */
  ALLOCATOR_JOB_FAILED = 1,

  /**
   * Its result is wrong.
   */
  ALLOCATOR_JOB_WRONG = 2,
};

/**
 * A job, for allocator_counter_fail_each(), allocator_counter_fail_from_each() and
 * allocator_stress_run(): it asks for memory, frees all of it, and compares its result
 * with the right one. It does the same in each call.
 */
typedef enum allocator_job_result (*allocator_job_function)(void *context);

#endif // ALLOCATOR_TYPE_H
