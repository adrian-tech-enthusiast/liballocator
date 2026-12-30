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

# @file without_malloc.sh
# @brief Checks the library for a device that has no malloc().
#
# It builds the library with ALLOCATOR_WITHOUT_MALLOC, and looks for the names
# of C's memory functions in what the compiler made. Then it runs the unit tests
# with this library: they bring an allocator of their own. A program that sets
# none must get no block.
#
# It needs libnum for the library, and libprng and libtest for the unit tests.
# .github/build.sh fetches all of them.
#
# Environment:
#   DEV_PREFIX  a folder that holds them already, as for .github/build.sh
#
# @usage
#   .github/build.sh && .github/checks/without_malloc.sh

COMPILER=${CC:-gcc};
FLAGS=(-std=c11 -O2 -g -Wall -Wextra -Werror -pedantic-errors -Iinclude);
# The names that must not be there.
MEMORY_FUNCTIONS='malloc|calloc|realloc|aligned_alloc|free';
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
#   fail "the tests did not compile.";
fail() {
  local message=$1;
  echo "Error: $message" >&2;
  exit 1;
}

# Find the library's folder, and start with an empty folder for the files.
script_path=$(readlink -f "$0");
checks_path=$(dirname "$script_path");
cd "$checks_path/../.." || exit 1;
if [ ! -d "$TEST_PINS_PATH" ]; then
  fail "libprng and libtest are not in $TEST_PINS_PATH. Without DEV_PREFIX, .github/build.sh puts them there.";
fi;
project_path=$PWD;
# The library itself needs the header of libnum.
FLAGS+=(-I"$PINS_PATH/include");
PIN_FLAGS=(-I"$TEST_PINS_PATH/include" -L"$TEST_PINS_PATH/lib" -L"$PINS_PATH/lib");
PIN_FLAGS+=(-Wl,-rpath-link,"$TEST_PINS_PATH/lib" -Wl,-rpath-link,"$PINS_PATH/lib" -lprng -ltest);
build_path="$project_path/build/without-malloc";
rm -rf "$build_path" && mkdir -p "$build_path";
if [ $? -ne 0 ]; then
  fail "cannot clean up $build_path.";
fi;

# Build the library.
for source_file in src/*.c; do
  source_name=$(basename "$source_file" .c);
  "$COMPILER" "${FLAGS[@]}" -DALLOCATOR_WITHOUT_MALLOC -c -o "$build_path/$source_name.o" "$source_file";
  if [ $? -ne 0 ]; then
    fail "$source_file did not compile.";
  fi;
done;

# Look for the names, in the list of what the library needs from outside.
nm --undefined-only --format=posix "$build_path"/*.o > "$build_path/names.txt";
if [ $? -ne 0 ]; then
  fail "nm cannot read the library.";
fi;
if grep -E "^($MEMORY_FUNCTIONS) " "$build_path/names.txt"; then
  fail "the library still calls the functions above.";
fi;
echo '[Passed] the library calls no memory function of C.';

# Run the unit tests with it. The programs with a main() of their own stay out.
test_sources=();
for source_file in tests/*.c; do
  if [[ "$source_file" != *_main.c ]]; then
    test_sources+=("$source_file");
  fi;
done;
"$COMPILER" "${FLAGS[@]}" -o "$build_path/tests.app" "${test_sources[@]}" "$build_path"/*.o "${PIN_FLAGS[@]}";
if [ $? -ne 0 ]; then
  fail "the tests did not compile.";
fi;
LD_LIBRARY_PATH="$TEST_PINS_PATH/lib:$PINS_PATH/lib" "$build_path/tests.app";
if [ $? -ne 0 ]; then
  fail "the tests failed.";
fi;

# A program without an allocator.
"$COMPILER" "${FLAGS[@]}" -o "$build_path/unset.app" .github/checks/without_malloc/unset.c "$build_path"/*.o;
if [ $? -ne 0 ]; then
  fail "unset.c did not compile.";
fi;
"$build_path/unset.app";
if [ $? -ne 0 ]; then
  fail "a program without an allocator got a block.";
fi;
echo 'The library works without malloc().';
