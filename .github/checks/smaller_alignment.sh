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

# @file smaller_alignment.sh
# @brief Checks the arena and the pool as on a machine that aligns to 8 bytes, not to 16.
#
# A long double of 8 bytes gives such a machine: Apple's ARM computers have it,
# and gcc makes it on a PC with -mlong-double-64. What stands before a block of
# the arena is larger than the alignment then. The arena and the pool get many calls,
# under gcc's sanitizers.
#
# It needs libprng and libtest, which .github/build.sh fetches for the unit tests.
#
# Environment:
#   DEV_PREFIX  a folder that holds them already, as for .github/build.sh
#
# @usage
#   .github/build.sh && .github/checks/smaller_alignment.sh

COMPILER=${CC:-gcc};
FLAGS=(-std=c11 -O1 -g -Wall -Wextra -Werror -pedantic-errors -mlong-double-64);
SANITIZER_FLAGS=(-fsanitize=address,undefined -fno-sanitize-recover=all);
# A mistake in the arena's sizes can make a call go on without end.
SECONDS_LIMIT=300;
# What the program needs from the tests.
TEST_SOURCES=(tests/arena_calls.c tests/chosen_allocator.c tests/marked_block.c tests/pool_calls.c tests/random_calls.c);
# Where .github/build.sh has the libraries that only the tests need: where it puts
# them itself, or in DEV_PREFIX.
PINS_PATH=build/deps/unit-tests;
if [ -n "${DEV_PREFIX:-}" ]; then
  PINS_PATH=$(readlink -f "$DEV_PREFIX");
fi;
TEST_PINS_PATH="$PINS_PATH/tests";

# Function to end the script with a message.
#
# Arguments:
#   $1 - What failed.
#
# Usage:
#   fail "arena.c did not compile.";
fail() {
  local message=$1;
  echo "Error: $message" >&2;
  exit 1;
}

# Find the library's folder, and start with an empty folder for the program.
script_path=$(readlink -f "$0");
checks_path=$(dirname "$script_path");
cd "$checks_path/../.." || exit 1;
if [ ! -d "$TEST_PINS_PATH" ]; then
  fail "libprng and libtest are not in $TEST_PINS_PATH. Without DEV_PREFIX, .github/build.sh puts them there.";
fi;
PIN_FLAGS=(-I"$TEST_PINS_PATH/include" -I"$PINS_PATH/include" -L"$TEST_PINS_PATH/lib" -L"$PINS_PATH/lib");
PIN_FLAGS+=(-Wl,-rpath-link,"$TEST_PINS_PATH/lib" -Wl,-rpath-link,"$PINS_PATH/lib" -lprng -ltest);
build_path="$PWD/build/smaller-alignment";
rm -rf "$build_path" && mkdir -p "$build_path";
if [ $? -ne 0 ]; then
  fail "cannot clean up $build_path.";
fi;

"$COMPILER" "${FLAGS[@]}" "${SANITIZER_FLAGS[@]}" -o "$build_path/arena.app" .github/checks/smaller_alignment/arena.c "${TEST_SOURCES[@]}" src/*.c "${PIN_FLAGS[@]}";
if [ $? -ne 0 ]; then
  fail "arena.c did not compile.";
fi;
LD_LIBRARY_PATH="$TEST_PINS_PATH/lib:$PINS_PATH/lib" timeout "$SECONDS_LIMIT" "$build_path/arena.app";
if [ $? -ne 0 ]; then
  fail "the arena or the pool makes a mistake where the alignment is 8 bytes, or doesn't come to an end.";
fi;
echo 'The arena and the pool work with an alignment of 8 bytes.';

