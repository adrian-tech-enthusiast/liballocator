# liballocator

| **Language** | **Coverage** |
|---|---|
| ![C11](.github/language.svg) | [![coverage](.github/coverage.svg)](https://github.com/adrian-tech-enthusiast/liballocator/actions/workflows/unit-tests.yml) |

A C library for all memory of a program: one place that allocates, resizes and frees, and that a
program can replace.

## Features

- **Three functions** take the place of `malloc()`, `calloc()`, `realloc()` and `free()`.
- **The size is checked:** you give the number of items and the size of one. A 0 is refused, and so is
  a product that is too large for a `size_t`. Otherwise it would wrap around, and the block would be
  too short.
- **Your own allocator,** set with one call: every library that allocates here uses it too.
- **Without `malloc()`:** a device that has none builds the library without it, and takes its blocks
  from one array of a fixed size.
- **For tests:** a counter says how many blocks are left, and makes a chosen call fail.
- **Nothing is added to a block.** AddressSanitizer and Valgrind see it as it is, and find a leak, a
  block that is freed twice, or one byte too many.
- **gcc's static analyzer sees through it,** with a small header for that check.
- **No dependencies:** plain C11 and its standard library.

## Requirements

You need a C compiler, such as `gcc` or `clang`.

## Installation

The newest version is on the
[releases page](https://github.com/adrian-tech-enthusiast/liballocator/releases). These commands install
version 1.0.0:

1. Download the library and its headers:

   ```bash
   VERSION=v1.0.0
   sudo curl -fL https://github.com/adrian-tech-enthusiast/liballocator/releases/download/$VERSION/liballocator.so -o /usr/local/lib/liballocator.so
   for header in allocator allocator_type allocator_counter allocator_arena allocator_analyzer; do
     sudo curl -fL https://raw.githubusercontent.com/adrian-tech-enthusiast/liballocator/$VERSION/include/$header.h -o /usr/local/include/$header.h
   done
   ```

2. Tell the system where it is. The second command prints the path when it is found:

   ```bash
   sudo ldconfig
   ldconfig -p | grep liballocator.so
   ```

To put the library into your program instead, link `liballocator.a` from the same release. To build
both yourself, clone the repository and run `.github/build.sh install`, which writes to `/usr/local`,
or to the folder in `PREFIX`.

## Usage

### Example: a list that grows

```c
#include <stdio.h>
#include <stdlib.h>
#include <allocator.h>

int main(void) {
  // Room for 3 numbers.
  int *squares = allocator_allocate(3, sizeof(int));
  if (squares == NULL) {
    fprintf(stderr, "Error: there is no memory left.\n");
    return EXIT_FAILURE;
  }

  // Room for 6. The old block stays valid until there is a new one.
  int *more_squares = allocator_resize(squares, 6, sizeof(int));
  if (more_squares == NULL) {
    fprintf(stderr, "Error: there is no memory left.\n");
    allocator_free(squares);
    return EXIT_FAILURE;
  }

  for (int i = 0; i < 6; i++) {
    more_squares[i] = i * i;
  }
  printf("The last square is %d.\n", more_squares[5]);
  allocator_free(more_squares);
  return EXIT_SUCCESS;
}
```

It prints:

```
The last square is 25.
```

A new block holds bytes that nobody set, as with `malloc()`. Give each value its start in a loop.

### Your own allocator

Without a word from you, the blocks come from `malloc()`. A program that wants something else fills a
`struct allocator`, and sets it at its start. This one shows each call:

```c
#include <stdio.h>
#include <stdlib.h>
#include <allocator.h>

static void *show_allocate(size_t size, void *context) {
  FILE *stream = context;
  fprintf(stream, "allocate %zu bytes\n", size);
  return malloc(size);
}

static void *show_resize(void *block, size_t size, void *context) {
  FILE *stream = context;
  fprintf(stream, "resize to %zu bytes\n", size);
  return realloc(block, size);
}

static void show_free(void *block, void *context) {
  FILE *stream = context;
  fprintf(stream, "free\n");
  free(block);
}

int main(void) {
  // The last value is the context: each function gets it.
  struct allocator shown = {show_allocate, show_resize, show_free, stdout};
  if (allocator_set(&shown) != 0) {
    fprintf(stderr, "Error: the allocator was refused.\n");
    return EXIT_FAILURE;
  }

  double *prices = allocator_allocate(4, sizeof(double));
  if (prices == NULL) {
    fprintf(stderr, "Error: there is no memory left.\n");
    return EXIT_FAILURE;
  }
  allocator_free(prices);
  return EXIT_SUCCESS;
}
```

It prints:

```
allocate 32 bytes
free
```

- **Set it once, before the first block and the first thread.** After the first request for a block it
  is refused, because that block would go back to the wrong allocator.
- **Your functions** give blocks that are aligned like those of `malloc()`, are safe with threads when
  your program has several, and never call this library. They never see a size of 0, or `NULL` for a
  block.
- **Don't load a second copy of the library while the program runs,** as `dlopen()` does with a plugin
  that has it inside. There would be two allocators, and a block could go back to the wrong one.

### A test for "no memory left"

`malloc()` almost never fails, so what a program does then is rarely tested. With the counter, a test
makes each call fail in turn, and sees whether a block is left:

```c
#include <stdio.h>
#include <stdlib.h>
#include <allocator.h>
#include <allocator_counter.h>

// The function to test: it needs two blocks, and gives 1 when there is no memory.
static int use_two_blocks(void) {
  int *first = allocator_allocate(10, sizeof(int));
  if (first == NULL) {
    return 1;
  }
  int *second = allocator_allocate(10, sizeof(int));
  if (second == NULL) {
    allocator_free(first);
    return 1;
  }
  allocator_free(first);
  allocator_free(second);
  return 0;
}

int main(void) {
  // NULL: the blocks come from malloc().
  struct allocator_counter counter;
  if (allocator_counter_start(&counter, NULL) != 0) {
    return EXIT_FAILURE;
  }
  struct allocator counting = allocator_counter_functions(&counter);
  if (allocator_set(&counting) != 0) {
    return EXIT_FAILURE;
  }

  // The first call fails, then the second one, and so on, until none is left to fail.
  size_t failing_call = 1;
  allocator_counter_fail_once(&counter, failing_call);
  while (use_two_blocks() != 0) {
    printf("Call %zu failed: %zu blocks are left.\n", failing_call, allocator_counter_blocks(&counter));
    failing_call++;
    allocator_counter_fail_once(&counter, failing_call);
  }
  return EXIT_SUCCESS;
}
```

It prints:

```
Call 1 failed: 0 blocks are left.
Call 2 failed: 0 blocks are left.
```

`allocator_counter_fail_from()` makes all later calls fail too, and `allocator_counter_fail_none()`
ends it.

### A device without `malloc()`

Compile the library with `ALLOCATOR_WITHOUT_MALLOC`. Then it calls no memory function of C, and gives
no block until your program has set its own allocator:

```bash
gcc -std=c11 -O2 -DALLOCATOR_WITHOUT_MALLOC -Iinclude -c src/*.c
ar rcs liballocator.a *.o
```

The arena is an allocator for this. It hands out pieces of one array, and says how large the array
has to be:

```c
#include <stdio.h>
#include <stdlib.h>
#include <allocator.h>
#include <allocator_arena.h>

int main(void) {
  // They have to stay as long as the program uses memory.
  static unsigned char memory[4096];
  static struct allocator_arena arena;
  if (allocator_arena_start(&arena, memory, sizeof(memory)) != 0) {
    return EXIT_FAILURE;
  }
  struct allocator pieces = allocator_arena_functions(&arena);
  if (allocator_set(&pieces) != 0) {
    return EXIT_FAILURE;
  }

  int *numbers = allocator_allocate(10, sizeof(int));
  if (numbers == NULL) {
    fprintf(stderr, "Error: the array is full.\n");
    return EXIT_FAILURE;
  }
  allocator_free(numbers);
  printf("An array of %zu bytes is enough.\n", allocator_arena_peak(&arena));
  return EXIT_SUCCESS;
}
```

It prints, on a 64-bit PC:

```
An array of 79 bytes is enough.
```

- **Each block costs a little more** than its own bytes: 16 before it, and up to 15 so that the next
  one is aligned. The number above also has 15 for an array that starts at any address.
- **It is for few blocks:** each call goes through them from the start of the array.
- **It hides mistakes** from AddressSanitizer and Valgrind, which see one array. Test your program
  without it, too.
- **It is for one thread at a time,** and never waits for another. A program with several threads puts
  its own lock around it, in three functions of its own. This is the first one; the other two do the
  same around `resize` and `release`. Without the lock, the third one leaves the block alone: a lost
  block is better than two threads in the arena at once.

```c
struct locked_arena {
  struct allocator arena; // What allocator_arena_functions() gave.
  mtx_t lock;             // From <threads.h>. Use the lock of your system.
};

static void *allocate_locked(size_t size, void *context) {
  struct locked_arena *locked = context;
  if (mtx_lock(&locked->lock) != thrd_success) {
    return NULL;
  }
  void *block = locked->arena.allocate(size, locked->arena.context);
  (void)mtx_unlock(&locked->lock);
  return block;
}
```

### gcc's static analyzer

`gcc -fanalyzer` knows `malloc()` and `free()` by their names, and says nothing about a leak behind
other functions. `allocator_analyzer.h` shows it what the three functions do. For that check, and only
there, let it take the place of `allocator.h`, with a file in a folder of its own:

```bash
mkdir analyzer
echo '#include <allocator_analyzer.h>' > analyzer/allocator.h
gcc -fanalyzer -Wsystem-headers -Ianalyzer -c my_program.c
```

Without `-Wsystem-headers`, gcc is silent about a leak on a path that ends in `return NULL;`: `NULL`
is a macro of a system header. With the library in `/usr/local`, a folder of the system for gcc, it
would miss a block that is freed twice too.

The shared checks of [c-library-ci](https://github.com/adrian-tech-enthusiast/c-library-ci), from version
1.8.0 on, put this header in place for a library that names liballocator in `.github/deps.txt`. They
don't set `-Wsystem-headers`.

### Compiling

Save the example as `my_program.c`, and link it with the library:

```bash
gcc -o my_program my_program.c -lallocator
```

## API

Each function is described in its header, [`allocator.h`](include/allocator.h),
[`allocator_counter.h`](include/allocator_counter.h) or [`allocator_arena.h`](include/allocator_arena.h).
`struct allocator` stands in [`allocator_type.h`](include/allocator_type.h), which all three include:

| Function | What it does |
|---|---|
| `allocator_set()` | sets your own allocator, a `struct allocator` |
| `allocator_allocate()` | gives a block for a number of items |
| `allocator_resize()` | gives a block another size, and keeps what it holds |
| `allocator_free()` | frees a block |
| `allocator_counter_start()` | starts a counter in front of another allocator |
| `allocator_counter_functions()` | gives the counter as an allocator |
| `allocator_counter_blocks()`, `allocator_counter_calls()` | give the blocks in use, and the calls that asked for memory |
| `allocator_counter_fail_once()`, `allocator_counter_fail_from()` | make one later call fail, or that one and all after it |
| `allocator_counter_fail_none()` | makes no call fail any more |
| `allocator_arena_start()` | starts an arena in an array |
| `allocator_arena_functions()` | gives the arena as an allocator |
| `allocator_arena_peak()` | tells how large the array has to be |

## Contributing

Bug reports and pull requests are welcome.

1. Fork the repository, and create a branch for your change.
2. Make the change with a test for it, and run `.github/build.sh`, which builds the library and runs
   the tests.
3. Open a pull request that says what you changed and why.

## License

This library is licensed under the GNU General Public License v3.0. See [LICENSE](LICENSE).

## Contact

Mr. Adrián Morelos, <adrian.tech.enthusiast@gmail.com>
