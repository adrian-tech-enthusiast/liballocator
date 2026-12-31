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
 * @file allocator_arena.c
 * @brief Blocks of any size in one array of the program, each in the first place where it
 *   fits.
 */

#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <num.h>
#include "../include/allocator.h"
#include "../include/allocator_arena.h"
#include "alignment.h"
#include "complete_allocator.h"

/**
 * What stands before each block. The array is a row of pieces, and each ends
 * where the next one starts. So a free piece needs no list.
 *
 * The array has a type of its own, unsigned char. So this is copied into it and
 * out of it, and never read through a pointer.
 */
struct arena_piece {

  /**
   * The size of the piece in bytes, with these fields.
   *
   * @var size_t size.
   */
  size_t size;

  /**
   * True when it holds a block; false when it is free.
   *
   * @var bool is_used.
   */
  bool is_used;
};

/**
 * Where the block starts in its piece: the size of the fields, rounded up. The
 * size of every piece is a multiple of this, not only of the alignment, which can
 * be smaller. So what is left of a free piece always has room for its own fields.
 */
#define ARENA_BLOCK_START ((sizeof(struct arena_piece) + ALLOCATOR_ALIGNMENT - 1) / ALLOCATOR_ALIGNMENT * ALLOCATOR_ALIGNMENT)

/**
 * Read what stands before a block.
 *
 * @param const struct allocator_arena *arena
 *   The arena.
 * @param size_t position
 *   Where the piece starts.
 *
 * @return struct arena_piece
 *   The fields.
 */
static struct arena_piece arena_read_piece(const struct allocator_arena *arena, size_t position) {
  struct arena_piece piece;
  memcpy(&piece, arena->memory + position, sizeof(piece));
  return piece;
}

/**
 * Write what stands before a block.
 *
 * @param struct allocator_arena *arena
 *   The arena.
 * @param size_t position
 *   Where the piece starts.
 * @param size_t size
 *   The size of the piece.
 * @param bool is_used
 *   True when it holds a block; false when it is free.
 */
static void arena_write_piece(struct allocator_arena *arena, size_t position, size_t size, bool is_used) {
  struct arena_piece piece = {.size = size, .is_used = is_used};
  memcpy(arena->memory + position, &piece, sizeof(piece));
}

/**
 * Find where the piece of a block starts.
 *
 * @param const struct allocator_arena *arena
 *   The arena.
 * @param const void *block
 *   The block.
 *
 * @return size_t
 *   The position of its piece.
 */
static size_t arena_find_position(const struct allocator_arena *arena, const void *block) {
  const unsigned char *bytes = block;
  return (size_t)(bytes - arena->memory) - ARENA_BLOCK_START;
}

/**
 * Give the size of the piece that a block needs.
 *
 * @param const struct allocator_arena *arena
 *   The arena.
 * @param size_t size
 *   The size of the block in bytes.
 *
 * @return size_t
 *   The size of the piece. 0 when the block is larger than the whole arena: to
 *   round such a size up could wrap around.
 */
static size_t arena_piece_size_for(const struct allocator_arena *arena, size_t size) {
  if (size > arena->size) {
    return 0;
  }
  size_t block_count = num_divide_up(size, ARENA_BLOCK_START);
  return ARENA_BLOCK_START + block_count * ARENA_BLOCK_START;
}

/**
 * Give the size of a piece together with all free ones right behind it.
 *
 * @param const struct allocator_arena *arena
 *   The arena.
 * @param size_t position
 *   Where the piece starts.
 *
 * @return size_t
 *   The size of all of them.
 */
static size_t arena_joined_size(const struct allocator_arena *arena, size_t position) {
  struct arena_piece piece = arena_read_piece(arena, position);
  size_t joined_size = piece.size;
  while (position + joined_size < arena->size) {
    struct arena_piece next = arena_read_piece(arena, position + joined_size);
    if (next.is_used) {
      break;
    }
    joined_size += next.size;
  }
  return joined_size;
}

/**
 * Some free pieces, one right behind the other.
 */
struct arena_stretch {

  /**
   * Where the first one starts.
   *
   * @var size_t position.
   */
  size_t position;

  /**
   * The size of all of them in bytes, with their fields. 0 stands for no stretch.
   *
   * @var size_t size.
   */
  size_t size;
};

/**
 * Find the next free stretch.
 *
 * @param const struct allocator_arena *arena
 *   The arena.
 * @param size_t start
 *   Where the piece starts that is looked at first, or the size of the arena.
 *
 * @return struct arena_stretch
 *   The stretch. Its size is 0 when none is left.
 */
static struct arena_stretch arena_next_stretch(const struct allocator_arena *arena, size_t start) {
  size_t position = start;
  while (position < arena->size) {
    struct arena_piece piece = arena_read_piece(arena, position);
    if (!piece.is_used) {
      size_t size = arena_joined_size(arena, position);
      return (struct arena_stretch){.position = position, .size = size};
    }
    position += piece.size;
  }
  return (struct arena_stretch){.position = position, .size = 0};
}

/**
 * Use the start of a stretch for a piece, and leave the rest free.
 *
 * @param struct allocator_arena *arena
 *   The arena.
 * @param struct arena_stretch stretch
 *   The stretch.
 * @param size_t piece_size
 *   The size of the piece, which isn't larger.
 */
static void arena_use_stretch(struct allocator_arena *arena, struct arena_stretch stretch, size_t piece_size) {
  size_t end = stretch.position + piece_size;
  arena_write_piece(arena, stretch.position, piece_size, true);
  if (stretch.size > piece_size) {
    arena_write_piece(arena, end, stretch.size - piece_size, false);
  }
  if (end > arena->highest_end) {
    arena->highest_end = end;
  }
}

/**
 * Put a piece into the first free stretch that is large enough.
 *
 * @param struct allocator_arena *arena
 *   The arena.
 * @param size_t piece_size
 *   The size of the piece.
 *
 * @return void*
 *   The block in it, or NULL when no stretch is large enough.
 */
static void* arena_place(struct allocator_arena *arena, size_t piece_size) {
  struct arena_stretch stretch = arena_next_stretch(arena, 0);
  while (stretch.size != 0) {
    if (stretch.size >= piece_size) {
      arena_use_stretch(arena, stretch, piece_size);
      return arena->memory + stretch.position + ARENA_BLOCK_START;
    }

    // It becomes one piece, so that the next call has fewer of them to look at.
    arena_write_piece(arena, stretch.position, stretch.size, false);
    stretch = arena_next_stretch(arena, stretch.position + stretch.size);
  }
  return NULL;
}

/**
 * Allocate a block in the array.
 *
 * @param size_t size
 *   The size in bytes.
 * @param void *context
 *   The arena.
 *
 * @return void*
 *   The block, or NULL when there is no room.
 */
static void* allocate_in_arena(size_t size, void *context) {
  struct allocator_arena *arena = context;
  size_t piece_size = arena_piece_size_for(arena, size);
  if (piece_size == 0) {
    return NULL;
  }
  return arena_place(arena, piece_size);
}

/**
 * Free a block. Its piece is joined with others when a call looks for room.
 *
 * @param void *block
 *   The block.
 * @param void *context
 *   The arena.
 */
static void free_in_arena(void *block, void *context) {
  struct allocator_arena *arena = context;
  size_t position = arena_find_position(arena, block);
  struct arena_piece piece = arena_read_piece(arena, position);
  arena_write_piece(arena, position, piece.size, false);
}

/**
 * Move a block into a larger piece in another place.
 *
 * @param struct allocator_arena *arena
 *   The arena.
 * @param void *block
 *   The block.
 * @param size_t piece_size
 *   The size of the new piece. All of the old block fits.
 *
 * @return void*
 *   The new block, or NULL when there is no room, and then the old one is as it was.
 */
static void* arena_move_block(struct allocator_arena *arena, void *block, size_t piece_size) {
  void *new_block = arena_place(arena, piece_size);
  if (new_block == NULL) {
    return NULL;
  }
  size_t position = arena_find_position(arena, block);
  struct arena_piece old_piece = arena_read_piece(arena, position);
  memcpy(new_block, block, old_piece.size - ARENA_BLOCK_START);
  free_in_arena(block, arena);
  return new_block;
}

/**
 * Give a block another size: where it is, when there is room behind it, or in
 * another place.
 *
 * @param void *block
 *   The block.
 * @param size_t size
 *   The new size in bytes.
 * @param void *context
 *   The arena.
 *
 * @return void*
 *   The block, or NULL when there is no room, and then the old one is as it was.
 */
static void* resize_in_arena(void *block, size_t size, void *context) {
  struct allocator_arena *arena = context;
  size_t piece_size = arena_piece_size_for(arena, size);
  if (piece_size == 0) {
    return NULL;
  }
  size_t position = arena_find_position(arena, block);
  size_t joined_size = arena_joined_size(arena, position);
  if (joined_size < piece_size) {
    return arena_move_block(arena, block, piece_size);
  }
  struct arena_stretch stretch = {.position = position, .size = joined_size};
  arena_use_stretch(arena, stretch, piece_size);
  return block;
}

/**
 * Tell whether there is an arena that was started.
 *
 * @param const struct allocator_arena *arena
 *   The arena, or NULL.
 *
 * @return bool
 *   True when it has an array, which its start gives it.
 */
static bool arena_is_started(const struct allocator_arena *arena) {
  return arena != NULL && arena->memory != NULL;
}

/**
 * Put the functions of an arena together. It doesn't have to be started.
 *
 * @param struct allocator_arena *arena
 *   The arena.
 *
 * @return struct allocator
 *   The allocator.
 */
static struct allocator arena_make_functions(struct allocator_arena *arena) {
  struct allocator functions = {.allocate = allocate_in_arena, .resize = resize_in_arena, .release = free_in_arena, .context = arena};
  return functions;
}

/**
 * Tell whether an arena can start, without a change to anything.
 *
 * @param const struct allocator_arena *arena
 *   The arena, or NULL.
 * @param const void *memory
 *   The array, or NULL.
 * @param size_t size
 *   Its size in bytes.
 *
 * @return bool
 *   True when both are there, and the array has room for one block.
 */
static bool arena_can_start(const struct allocator_arena *arena, const void *memory, size_t size) {
  if (arena == NULL || memory == NULL) {
    return false;
  }

  // One piece needs room for its fields, and for a block of the smallest size.
  size_t skipped_size = allocator_internal_skipped_size(memory);
  return size >= skipped_size + ARENA_BLOCK_START + ARENA_BLOCK_START;
}

/** {@inheritdoc} */
enum allocator_status allocator_arena_start(struct allocator_arena *arena, void *memory, size_t size) {
  if (!arena_can_start(arena, memory, size)) {
    return ALLOCATOR_BAD_ARGUMENT;
  }
  size_t skipped_size = allocator_internal_skipped_size(memory);
  unsigned char *bytes = memory;
  arena->memory = bytes + skipped_size;
  arena->size = (size - skipped_size) / ARENA_BLOCK_START * ARENA_BLOCK_START;
  arena->highest_end = 0;
  arena_write_piece(arena, 0, arena->size, false);
  return ALLOCATOR_OK;
}

/** {@inheritdoc} */
enum allocator_status allocator_arena_install(struct allocator_arena *arena, void *memory, size_t size) {
  if (!arena_can_start(arena, memory, size)) {
    return ALLOCATOR_BAD_ARGUMENT;
  }

  // The choice comes first: an arena that is in use already keeps its blocks then.
  struct allocator functions = arena_make_functions(arena);
  enum allocator_status status = allocator_set(&functions);
  if (status != ALLOCATOR_OK) {
    return status;
  }
  return allocator_arena_start(arena, memory, size);
}

/** {@inheritdoc} */
struct allocator allocator_arena_functions(struct allocator_arena *arena) {
  if (!arena_is_started(arena)) {
    return allocator_internal_without_functions();
  }
  return arena_make_functions(arena);
}

/** {@inheritdoc} */
size_t allocator_arena_needed_size(const struct allocator_arena *arena) {
  if (!arena_is_started(arena)) {
    return SIZE_MAX;
  }
  if (arena->highest_end == 0) {
    return 0;
  }

  // No piece ever ended behind this place, and each one took the first one where
  // it fits. So with the same calls, each block gets the same place in an array
  // that ends there. What such an array can lose before its first aligned
  // address comes on top.
  return arena->highest_end + ALLOCATOR_ALIGNMENT - 1;
}

/** {@inheritdoc} */
size_t allocator_arena_free_bytes(const struct allocator_arena *arena) {
  if (!arena_is_started(arena)) {
    return SIZE_MAX;
  }
  size_t free_size = 0;
  struct arena_stretch stretch = arena_next_stretch(arena, 0);
  while (stretch.size != 0) {
    free_size += stretch.size - ARENA_BLOCK_START;
    stretch = arena_next_stretch(arena, stretch.position + stretch.size);
  }
  return free_size;
}

/** {@inheritdoc} */
size_t allocator_arena_largest_block(const struct allocator_arena *arena) {
  if (!arena_is_started(arena)) {
    return SIZE_MAX;
  }
  size_t largest_size = 0;
  struct arena_stretch stretch = arena_next_stretch(arena, 0);
  while (stretch.size != 0) {
    size_t block_size = stretch.size - ARENA_BLOCK_START;
    if (block_size > largest_size) {
      largest_size = block_size;
    }
    stretch = arena_next_stretch(arena, stretch.position + stretch.size);
  }
  return largest_size;
}
