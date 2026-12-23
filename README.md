# liballocator

| **Language** | **Coverage** |
|---|---|
| ![C11](.github/language.svg) | [![coverage](.github/coverage.svg)](https://github.com/adrian-tech-enthusiast/liballocator/actions/workflows/unit-tests.yml) |

A C library for all memory of a program: one place that allocates, resizes and frees, and that a
program can replace. In development, with no release yet.

## Features

- **Three functions** take the place of `malloc()`, `calloc()`, `realloc()` and `free()`.
- **The size is checked:** you give the number of items and the size of one. A 0 is refused, and so is
  a product that is too large for a `size_t`. Otherwise it would wrap around, and the block would be
  too short.
- **Your own allocator,** set with one call: every library that allocates here uses it too.
- **Without `malloc()`:** a device that has none builds the library without it.
- **Nothing is added to a block.** AddressSanitizer and Valgrind see it as it is, and find a leak, a
  block that is freed twice, or one byte too many.
- **gcc's static analyzer sees through it,** with a small header for that check.
- **No dependencies:** plain C11 and its standard library.

## Requirements

You need a C compiler, such as `gcc` or `clang`.

## Installation

There is no release yet. To build the library yourself, clone the repository and run
`.github/build.sh install`, which writes to `/usr/local`, or to the folder in `PREFIX`:

```bash
git clone https://github.com/adrian-tech-enthusiast/liballocator.git
cd liballocator
.github/build.sh
sudo .github/build.sh install
sudo ldconfig
```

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
- **Your functions** give blocks that are aligned for every type, are safe with threads when your
  program has several, and never call this library. They never see a size of 0, or `NULL` for a block.
- **Don't load a second copy of the library while the program runs,** as `dlopen()` does with a plugin
  that has it inside. There would be two allocators, and a block could go back to the wrong one.

### A device without `malloc()`

Compile the library with `ALLOCATOR_WITHOUT_MALLOC`. Then it calls no memory function of C, and gives
no block until your program has set its own allocator:

```bash
gcc -std=c11 -O2 -DALLOCATOR_WITHOUT_MALLOC -Iinclude -c src/*.c
ar rcs liballocator.a *.o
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

### Compiling

Save the example as `my_program.c`, and link it with the library:

```bash
gcc -o my_program my_program.c -lallocator
```

## API

Each function is described in [`include/allocator.h`](include/allocator.h):

| Function | What it does |
|---|---|
| `allocator_set()` | sets your own allocator, a `struct allocator` |
| `allocator_allocate()` | gives a block for a number of items |
| `allocator_resize()` | gives a block another size, and keeps what it holds |
| `allocator_free()` | frees a block |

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
