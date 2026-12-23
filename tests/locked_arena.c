#include "locked_arena.h"

/**
 * Allocate a block while no other thread is in the arena.
 *
 * @param size_t size
 *   The size in bytes.
 * @param void *context
 *   The arena with its lock.
 *
 * @return void*
 *   The block, or NULL.
 */
static void *allocate_locked(size_t size, void *context) {
  struct locked_arena *locked = context;
  mtx_lock(&locked->lock);
  void *block = locked->arena.allocate(size, locked->arena.context);
  mtx_unlock(&locked->lock);
  return block;
}

/**
 * Give a block another size while no other thread is in the arena.
 *
 * @param void *block
 *   The block.
 * @param size_t size
 *   The new size in bytes.
 * @param void *context
 *   The arena with its lock.
 *
 * @return void*
 *   The block, or NULL.
 */
static void *resize_locked(void *block, size_t size, void *context) {
  struct locked_arena *locked = context;
  mtx_lock(&locked->lock);
  void *new_block = locked->arena.resize(block, size, locked->arena.context);
  mtx_unlock(&locked->lock);
  return new_block;
}

/**
 * Free a block while no other thread is in the arena.
 *
 * @param void *block
 *   The block.
 * @param void *context
 *   The arena with its lock.
 */
static void free_locked(void *block, void *context) {
  struct locked_arena *locked = context;
  mtx_lock(&locked->lock);
  locked->arena.free(block, locked->arena.context);
  mtx_unlock(&locked->lock);
}

/** {@inheritdoc} */
struct allocator locked_arena_functions(struct locked_arena *locked) {
  struct allocator functions = {allocate_locked, resize_locked, free_locked, locked};
  return functions;
}
