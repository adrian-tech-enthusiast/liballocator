#include <stdint.h>
#include <string.h>
#include "../include/allocator_arena.h"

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
   * 1 when it holds a block; 0 when it is free.
   *
   * @var size_t is_used.
   */
  size_t is_used;
};

/**
 * Every block starts at a multiple of this.
 */
#define ARENA_ALIGNMENT _Alignof(max_align_t)

/**
 * Where the block starts in its piece: the size of the fields, rounded up. The
 * size of every piece is a multiple of this, not only of the alignment, which can
 * be smaller. So what is left of a free piece always has room for its own fields.
 */
#define ARENA_BLOCK_START ((sizeof(struct arena_piece) + ARENA_ALIGNMENT - 1) / ARENA_ALIGNMENT * ARENA_ALIGNMENT)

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
static struct arena_piece read_piece(const struct allocator_arena *arena, size_t position) {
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
 * @param size_t is_used
 *   1 when it holds a block; 0 when it is free.
 */
static void write_piece(struct allocator_arena *arena, size_t position, size_t size, size_t is_used) {
  struct arena_piece piece = {size, is_used};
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
static size_t find_position(const struct allocator_arena *arena, const void *block) {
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
static size_t find_piece_size(const struct allocator_arena *arena, size_t size) {
  if (size > arena->size) {
    return 0;
  }
  return ARENA_BLOCK_START + (size + ARENA_BLOCK_START - 1) / ARENA_BLOCK_START * ARENA_BLOCK_START;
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
static size_t find_stretch(const struct allocator_arena *arena, size_t position) {
  struct arena_piece piece = read_piece(arena, position);
  size_t stretch = piece.size;
  while (position + stretch < arena->size) {
    struct arena_piece next = read_piece(arena, position + stretch);
    if (next.is_used == 1) {
      break;
    }
    stretch += next.size;
  }
  return stretch;
}

/**
 * Use the start of a stretch for a piece, and leave the rest free.
 *
 * @param struct allocator_arena *arena
 *   The arena.
 * @param size_t position
 *   Where the stretch starts.
 * @param size_t stretch
 *   Its size.
 * @param size_t piece_size
 *   The size of the piece, which isn't larger.
 */
static void take(struct allocator_arena *arena, size_t position, size_t stretch, size_t piece_size) {
  write_piece(arena, position, piece_size, 1);
  if (stretch > piece_size) {
    write_piece(arena, position + piece_size, stretch - piece_size, 0);
  }
  if (position + piece_size > arena->peak) {
    arena->peak = position + piece_size;
  }
}

/**
 * Put a piece into the first free stretch that is large enough. Free pieces on
 * the way are joined, so that the next call has fewer of them to look at.
 *
 * @param struct allocator_arena *arena
 *   The arena.
 * @param size_t piece_size
 *   The size of the piece.
 *
 * @return void*
 *   The block in it, or NULL when no stretch is large enough.
 */
static void *place(struct allocator_arena *arena, size_t piece_size) {
  size_t position = 0;
  while (position < arena->size) {
    struct arena_piece piece = read_piece(arena, position);
    if (piece.is_used == 0) {
      piece.size = find_stretch(arena, position);
      write_piece(arena, position, piece.size, 0);
    }
    if (piece.is_used == 0 && piece.size >= piece_size) {
      take(arena, position, piece.size, piece_size);
      return arena->memory + position + ARENA_BLOCK_START;
    }
    position += piece.size;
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
static void *allocate_in_arena(size_t size, void *context) {
  struct allocator_arena *arena = context;
  size_t piece_size = find_piece_size(arena, size);
  if (piece_size == 0) {
    return NULL;
  }
  return place(arena, piece_size);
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
static void *resize_in_arena(void *block, size_t size, void *context) {
  struct allocator_arena *arena = context;
  size_t piece_size = find_piece_size(arena, size);
  if (piece_size == 0) {
    return NULL;
  }
  size_t position = find_position(arena, block);
  size_t stretch = find_stretch(arena, position);
  if (stretch >= piece_size) {
    take(arena, position, stretch, piece_size);
    return block;
  }

  // The new piece is larger than the old one, so all of the old block fits.
  void *new_block = place(arena, piece_size);
  if (new_block == NULL) {
    return NULL;
  }
  struct arena_piece old_piece = read_piece(arena, position);
  memcpy(new_block, block, old_piece.size - ARENA_BLOCK_START);
  write_piece(arena, position, old_piece.size, 0);
  return new_block;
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
  size_t position = find_position(arena, block);
  struct arena_piece piece = read_piece(arena, position);
  write_piece(arena, position, piece.size, 0);
}

/** {@inheritdoc} */
int allocator_arena_start(struct allocator_arena *arena, void *memory, size_t size) {
  if (arena == NULL || memory == NULL) {
    return 1;
  }

  // The first piece starts at the first address that is aligned.
  size_t unaligned_size = (uintptr_t)memory % ARENA_ALIGNMENT;
  size_t skipped_size = (ARENA_ALIGNMENT - unaligned_size) % ARENA_ALIGNMENT;
  if (size < skipped_size + ARENA_BLOCK_START + ARENA_BLOCK_START) {
    return 1;
  }
  unsigned char *bytes = memory;
  arena->memory = bytes + skipped_size;
  arena->size = (size - skipped_size) / ARENA_BLOCK_START * ARENA_BLOCK_START;
  arena->peak = 0;
  write_piece(arena, 0, arena->size, 0);
  return 0;
}

/** {@inheritdoc} */
struct allocator allocator_arena_functions(struct allocator_arena *arena) {
  struct allocator functions = {allocate_in_arena, resize_in_arena, free_in_arena, arena};
  return functions;
}

/** {@inheritdoc} */
size_t allocator_arena_peak(const struct allocator_arena *arena) {
  if (arena->peak == 0) {
    return 0;
  }

  // No piece ever ended behind the peak, and each one took the first place where
  // it fits. So with the same calls, each block gets the same place in an array
  // that ends there. What such an array can lose before its first aligned
  // address comes on top.
  return arena->peak + ARENA_ALIGNMENT - 1;
}

/** {@inheritdoc} */
size_t allocator_arena_free_bytes(const struct allocator_arena *arena) {
  size_t free_size = 0;
  size_t position = 0;
  while (position < arena->size) {
    struct arena_piece piece = read_piece(arena, position);
    if (piece.is_used == 0) {
      piece.size = find_stretch(arena, position);
      free_size += piece.size - ARENA_BLOCK_START;
    }
    position += piece.size;
  }
  return free_size;
}

/** {@inheritdoc} */
size_t allocator_arena_largest_block(const struct allocator_arena *arena) {
  size_t largest_size = 0;
  size_t position = 0;
  while (position < arena->size) {
    struct arena_piece piece = read_piece(arena, position);
    if (piece.is_used == 0) {
      piece.size = find_stretch(arena, position);
      size_t block_size = piece.size - ARENA_BLOCK_START;
      if (block_size > largest_size) {
        largest_size = block_size;
      }
    }
    position += piece.size;
  }
  return largest_size;
}
