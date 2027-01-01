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
 * @file strict_main.c
 * @brief A program that starts with allocator_strict_install(), and writes into a block that it
 *   has freed.
 */

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include "../include/allocator.h"
#include "../include/allocator_strict.h"

/**
 * Free a block, and write into it. The strict allocator has kept it back, so the byte is still
 * there, and the write is found.
 *
 * @return int
 *   EXIT_SUCCESS when there was a block; otherwise EXIT_FAILURE.
 */
int main(void) {
  static struct allocator_strict strict;
  enum allocator_status status = allocator_strict_install(&strict, 1000);
  const char *text = allocator_status_text(status);
  printf("allocator_strict_install(): %s\n", text);
  unsigned char *block = allocator_allocate(1, 20);
  if (block == NULL) {
    return EXIT_FAILURE;
  }
  allocator_free(block);
  size_t earlier_count = allocator_strict_check(&strict);
  block[3] = 7;
  size_t count = allocator_strict_finish(&strict);
  printf("Mistakes before the write: %zu.\nMistakes at the end: %zu.\n", earlier_count, count);
  return EXIT_SUCCESS;
}
