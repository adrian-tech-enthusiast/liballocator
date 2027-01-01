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
 * @file allocator_analyzer.h
 * @brief Show gcc's static analyzer what the functions of allocator.h do.
 *
 * gcc's analyzer knows malloc(), calloc(), realloc() and free() by their names, and says nothing
 * about a leak behind other functions. With ALLOCATOR_FOR_ANALYZER, allocator.h takes its functions
 * for blocks from allocator_analyzer_functions.h, which has them in words that gcc knows. That is
 * only for this check: in a program it would go around the library.
 *
 * -DALLOCATOR_FOR_ANALYZER on the command line is the short way, as README.md shows. This header is
 * for a check that can only put another file in the place of allocator.h.
 */

#ifndef ALLOCATOR_ANALYZER_H
#define ALLOCATOR_ANALYZER_H

#ifndef ALLOCATOR_FOR_ANALYZER
#ifdef ALLOCATOR_H // The analyzer would see the ordinary functions, and find nothing behind them.
#error "include allocator_analyzer.h before allocator.h, or in its place."
#endif

/**
 * Tell allocator.h that the analyzer reads it.
 */
#define ALLOCATOR_FOR_ANALYZER
#endif

#include "allocator.h"

#endif // ALLOCATOR_ANALYZER_H
