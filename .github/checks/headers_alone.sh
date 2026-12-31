#!/bin/bash
#
# +----------------------------------------------------------------------+
# | Copyright 2026 Adrián Morelos                                        |
# +----------------------------------------------------------------------+
# | This source file is subject to the Apache License 2.0 that is        |
# | bundled with this package in the file LICENSE, and is available      |
# | through the World Wide Web at                                        |
# | <https://www.apache.org/licenses/LICENSE-2.0>.                       |
# |                                                                      |
# | SPDX-License-Identifier: Apache-2.0                                  |
# +----------------------------------------------------------------------+
# | Author: Adrián Morelos <https://github.com/adrian-tech-enthusiast>   |
# +----------------------------------------------------------------------+

# @file headers_alone.sh
# @brief Checks that allocator_size.h and allocator_overlap.h need no library.
#
# A library that only checks sizes and overlaps has no block to allocate, so it
# includes one of these headers and doesn't link this library. The program here
# is built in the same way, and calls each function of both headers.
#
# It needs no other library.
#
# @usage
#   .github/checks/headers_alone.sh

COMPILER=${CC:-gcc};
# Without optimization, the compiler keeps each call. So a function that isn't
# in the header is missing for sure.
FLAGS=(-std=c11 -O0 -Wall -Wextra -Werror -pedantic-errors -Iinclude);

# Function to end the script with a message.
#
# Arguments:
#   $1 - What failed.
#
# Usage:
#   fail "cannot clean up.";
fail() {
  local message=$1;
  echo "Error: $message" >&2;
  exit 1;
}

# Find the library's folder, and start with an empty folder for the program.
script_path=$(readlink -f "$0");
checks_path=$(dirname "$script_path");
cd "$checks_path/../.." || exit 1;
build_path="$PWD/build/headers-alone";
rm -rf "$build_path" && mkdir -p "$build_path";
if [ $? -ne 0 ]; then
  fail "cannot clean up $build_path.";
fi;

"$COMPILER" "${FLAGS[@]}" -o "$build_path/sizes.app" .github/checks/headers_alone/sizes.c;
if [ $? -ne 0 ]; then
  fail "sizes.c needs more than the two headers.";
fi;
"$build_path/sizes.app";
if [ $? -ne 0 ]; then
  fail "a function of the two headers gives a wrong answer.";
fi;
echo 'Sizes and overlaps need no library.';
