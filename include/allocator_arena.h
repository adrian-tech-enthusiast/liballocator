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
 * @file allocator_arena.h
 * @brief An allocator that hands out pieces of one array of a fixed size.
 *
 * It is for a device without malloc(), and for a program that must not use more
 * than a fixed amount of memory. When the array is full, a call gives NULL, and
 * every block stays as it is.
 *
 * - One thread at a time. Nothing here waits for another thread. A program
 *   with several gives allocator_set() three functions of its own, which take a
 *   lock, call the arena's and give the lock back. README.md shows how.
 * - Few blocks. A call goes through the pieces from the start of the array,
 *   so its time grows with their number.
 * - It hides mistakes. AddressSanitizer and Valgrind see one array. A write
 *   past the end of a block destroys the size of the next piece, and a block that is
 *   freed twice can take the memory from its next owner. They don't say so. Look for
 *   such mistakes without the arena, or with a strict allocator in front of it:
 *   allocator_strict.h.
 * - The rule about types. To store values of any type in an array that was
 *   declared as unsigned char is common practice, and gcc and clang accept it,
 *   but the C standard doesn't promise it.
 * - What NULL and SIZE_MAX mean stands in allocator_type.h, for all headers.
 */

#ifndef ALLOCATOR_ARENA_H
#define ALLOCATOR_ARENA_H

#include <stddef.h>
#include "allocator_status_codes.h"
#include "allocator_type.h"

/**
 * An arena. The program declares one, and it has to stay as long as the program
 * uses memory. Its fields are for the library only.
 */
struct allocator_arena {

  /**
   * The first piece, aligned for every type.
   *
   * @var unsigned char *memory.
   */
  unsigned char *memory;

  /**
   * The size of all pieces together, in bytes.
   *
   * @var size_t size.
   */
  size_t size;

  /**
   * Where the last piece that was ever in use ends, counted from the first one.
   *
   * @var size_t highest_end.
   */
  size_t highest_end;
};

/**
 * Start an arena, with all of its array free.
 *
 * Start it again only when none of its blocks is in use: it gives their memory anew.
 *
 * @param struct allocator_arena *arena
 *   The arena.
 * @param void *memory
 *   The array, which may start at any address. It has to stay as long as the
 *   program uses memory, and nobody else may write to it.
 * @param size_t size
 *   Its size in bytes. Besides its own bytes, each block needs room for its size
 *   and its alignment: up to 31 bytes on a 64-bit PC.
 *
 * @return enum allocator_status
 *   ALLOCATOR_OK when it is started. ALLOCATOR_BAD_ARGUMENT when a pointer is NULL, or when the
 *   array is too small for one block.
 */
enum allocator_status allocator_arena_start(struct allocator_arena *arena, void *memory, size_t size);

/**
 * Start an arena, and set it as the allocator of the program: every block comes from its array from
 * now on. It is the first thing that a program does, because allocator_set() has to come before the
 * first block.
 *
 * @param struct allocator_arena *arena
 *   The arena.
 * @param void *memory
 *   The array, as for allocator_arena_start().
 * @param size_t size
 *   Its size in bytes.
 *
 * @return enum allocator_status
 *   ALLOCATOR_OK when it is set. ALLOCATOR_BAD_ARGUMENT in the cases of allocator_arena_start(),
 *   and ALLOCATOR_TOO_LATE when an allocator is set or a block was asked for already.
 */
enum allocator_status allocator_arena_install(struct allocator_arena *arena, void *memory, size_t size);

/**
 * Give an arena as an allocator, for allocator_set() or as the source of another one.
 *
 * @param struct allocator_arena *arena
 *   The arena, which was started.
 *
 * @return struct allocator
 *   The allocator.
 */
struct allocator allocator_arena_functions(struct allocator_arena *arena);

/**
 * Tell how large an array has to be for what the program did so far.
 *
 * @param const struct allocator_arena *arena
 *   The arena.
 *
 * @return size_t
 *   A size in bytes that is enough for the same calls, wherever the array
 *   starts. A smaller one can be enough too. 0 when there was no block yet.
 */
size_t allocator_arena_needed_size(const struct allocator_arena *arena);

/**
 * Tell how many bytes are free. When they are in several places, no block can have all
 * of them: compare the number with allocator_arena_largest_block().
 *
 * @param const struct allocator_arena *arena
 *   The arena.
 *
 * @return size_t
 *   The bytes that one block in each free place could have, together. What stands
 *   before a block doesn't count.
 */
size_t allocator_arena_free_bytes(const struct allocator_arena *arena);

/**
 * Tell how large a new block can be now.
 *
 * @param const struct allocator_arena *arena
 *   The arena.
 *
 * @return size_t
 *   The largest size in bytes for which the next request gets a block. 0 when there is
 *   no room for any.
 */
size_t allocator_arena_largest_block(const struct allocator_arena *arena);

#endif // ALLOCATOR_ARENA_H
