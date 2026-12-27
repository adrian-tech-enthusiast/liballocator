/**
 * @file alignment.h
 * @brief Where a block may start, for the library only.
 */

#ifndef ALIGNMENT_H
#define ALIGNMENT_H

#include <stddef.h>

/**
 * Every block starts at a multiple of this, so it can hold a value of any type.
 */
#define ALLOCATOR_ALIGNMENT _Alignof(max_align_t)

/**
 * Give how many bytes of an array come before the first place where a block may start.
 *
 * @param const void *memory
 *   The array.
 *
 * @return size_t
 *   The number of bytes, less than ALLOCATOR_ALIGNMENT.
 */
size_t allocator_internal_skipped_size(const void *memory);

#endif // ALIGNMENT_H
