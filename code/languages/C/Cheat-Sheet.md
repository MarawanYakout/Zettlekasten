---
title: 'C17 Cheat Sheet (Linux, x86-64)'
---

# C17 Cheat Sheet

A one-page reference for the lessons in `src/`. Sizes and ranges are for 64-bit Linux (the LP64 data model); they differ on other platforms, which is exactly why `<stdint.h>` exists.

## Program Skeleton

```c
#include <stdio.h>    // printf, fopen, ...
#include <stdlib.h>   // malloc, free, exit, EXIT_SUCCESS

int main(int argc, char *argv[])   // or: int main(void)
{
    printf("Hello, %s!\n", argc > 1 ? argv[1] : "world");
    return EXIT_SUCCESS;           // 0 = success, non-zero = failure
}
```

Build: `gcc -std=c17 -Wall -Wextra -Wpedantic -O2 -g prog.c -o prog`

## Types and Format Specifiers

| Type | Bytes | Range (LP64) | `printf` | `scanf` |
| :--- | :--- | :--- | :--- | :--- |
| `char` | 1 | -128..127 on x86-64 (unsigned on ARM!) | `%c` (char), `%hhd` (number) | `%c` |
| `signed char` / `unsigned char` | 1 | -128..127 / 0..255 | `%hhd` / `%hhu` | `%hhd` / `%hhu` |
| `short` / `unsigned short` | 2 | -32768..32767 / 0..65535 | `%hd` / `%hu` | same |
| `int` / `unsigned int` | 4 | about +/-2.1 billion / 0..4294967295 | `%d` / `%u` | same |
| `long` / `unsigned long` | 8 (4 on Windows) | about +/-9.2e18 | `%ld` / `%lu` | same |
| `long long` / `unsigned long long` | 8 | about +/-9.2e18 | `%lld` / `%llu` | same |
| `float` | 4 | ~7 significant digits | `%f` `%e` `%g` | `%f` |
| `double` | 8 | ~15-16 significant digits | `%f` `%e` `%g` | `%lf` (note the `l`) |
| `long double` | 16 | x87 80-bit extended | `%Lf` | `%Lf` |
| `bool` (`<stdbool.h>`) | 1 | `false` (0), `true` (1) | `%d` | (none) |
| `size_t` | 8 | 0..SIZE_MAX | `%zu` | `%zu` |
| `ptrdiff_t` | 8 | signed difference of two pointers | `%td` | `%td` |
| `intmax_t` / `uintmax_t` | 8 | widest integer type | `%jd` / `%ju` | same |
| any pointer | 8 | an address | `%p` with a `(void *)` cast | `%p` |
| `int8_t` ... `int64_t` | 1..8 | exact width | `"%" PRId32`, `"%" PRId64` (`<inttypes.h>`) | `"%" SCNd64` |
| `uint8_t` ... `uint64_t` | 1..8 | exact width | `"%" PRIu64`, `"%" PRIx64` | `"%" SCNu64` |

Other conversions: `%x`/`%X` hex, `%o` octal, `%s` string, `%%` a literal percent sign. Limits live in `<limits.h>` (`INT_MAX`, `LONG_MIN`, `CHAR_BIT`) and `<float.h>` (`DBL_EPSILON`, `DBL_MAX`, `FLT_DIG`).

**printf flags:** `%[flags][width][.precision]conversion`

| Example | Output | Meaning |
| :--- | :--- | :--- |
| `printf("%5d", 42)` | `   42` | minimum width 5, right-aligned |
| `printf("%-5d|", 42)` | `42   \|` | `-` left-aligns |
| `printf("%05d", 42)` | `00042` | `0` pads with zeros |
| `printf("%+d", 42)` | `+42` | `+` always shows the sign |
| `printf("%.2f", 3.14159)` | `3.14` | precision = digits after the point |
| `printf("%#x", 255)` | `0xff` | `#` adds the `0x` prefix |
| `printf("%.3s", "abcdef")` | `abc` | precision on `%s` = max characters |
| `printf("%*d", 6, 42)` | `    42` | `*` takes the width from an argument |

**Literals:** `42` int, `42u` unsigned, `42L` long, `42LL` long long, `42ULL`, `0x2A` hex, `052` **octal** (a leading zero changes the base!), `3.14` double, `3.14f` float, `1e-9` double, `'A'` char (type `int`!), `"text"` string (`char[5]` incl. `'\0'`).

**Escapes:** `\n` newline, `\t` tab, `\\` backslash, `\'` `\"` quotes, `\0` null byte, `\xHH` hex byte, `\r` carriage return, `\a` bell.

## Operator Precedence (highest first)

| Level | Operators | Associativity |
| :--- | :--- | :--- |
| 1 | `()` call, `[]` index, `.` `->` member, `x++` `x--`, `(type){...}` compound literal | left to right |
| 2 | `++x` `--x`, unary `+` `-`, `!` `~`, `(type)` cast, `*` deref, `&` address-of, `sizeof`, `_Alignof` | right to left |
| 3 | `*` `/` `%` | left to right |
| 4 | `+` `-` | left to right |
| 5 | `<<` `>>` | left to right |
| 6 | `<` `<=` `>` `>=` | left to right |
| 7 | `==` `!=` | left to right |
| 8 | `&` (bitwise AND) | left to right |
| 9 | `^` (bitwise XOR) | left to right |
| 10 | `\|` (bitwise OR) | left to right |
| 11 | `&&` (short-circuit) | left to right |
| 12 | `\|\|` (short-circuit) | left to right |
| 13 | `?:` | right to left |
| 14 | `=` `+=` `-=` `*=` `/=` `%=` `<<=` `>>=` `&=` `^=` `\|=` | right to left |
| 15 | `,` (comma operator) | left to right |

Classic traps: `*p++` is `*(p++)`; `a & MASK == 0` is `a & (MASK == 0)`; `x << 1 + 1` is `x << 2`; `if (x = 5)` assigns. When in doubt, add parentheses.

**Arithmetic rules:** `7 / 2 == 3` (integer division truncates toward zero), `-7 / 2 == -3`, `-7 % 2 == -1` (the remainder takes the sign of the dividend). `char` and `short` are promoted to `int` before arithmetic. Mixing signed and unsigned converts the signed value to unsigned: `-1 < 1u` is **false**. Unsigned overflow wraps around (defined); signed overflow is **undefined behaviour**.

## Pointer Syntax

Read declarations from the name outward: right first, then left ("`p` is a pointer to ...").

| Declaration | Meaning |
| :--- | :--- |
| `int *p;` | `p` is a pointer to `int` |
| `int **pp;` | pointer to pointer to `int` |
| `int a[10];` | array of 10 `int` |
| `int *a[10];` | array of 10 pointers to `int` |
| `int (*a)[10];` | pointer to an array of 10 `int` |
| `int f(int);` | function taking `int`, returning `int` |
| `int *f(int);` | function returning a pointer to `int` |
| `int (*f)(int);` | pointer to a function taking `int`, returning `int` |
| `typedef int (*BinOp)(int, int);` | `BinOp` names that function-pointer type |
| `const int *p;` / `int const *p;` | pointer to a constant `int` (cannot write `*p`, can move `p`) |
| `int *const p;` | constant pointer to `int` (can write `*p`, cannot move `p`) |
| `const int *const p;` | neither can change |
| `void *p;` | generic pointer: converts to and from any object pointer without a cast; cannot be dereferenced |

| Expression | Meaning |
| :--- | :--- |
| `&x` | address of `x` |
| `*p` | the object `p` points to |
| `p->m` | same as `(*p).m` |
| `a[i]` | exactly `*(a + i)`; `p + i` advances by `i * sizeof *p` bytes |
| `q - p` | number of **elements** between two pointers into the same array (`ptrdiff_t`) |
| `sizeof a / sizeof a[0]` | element count of a real array (not of a pointer!) |

An array passed to a function **decays** to a pointer to its first element, so `sizeof` inside the function gives the pointer size. Always pass the length too: `void f(const int *a, size_t n)`.

## Common Standard Library Functions

| Header | Functions | Notes |
| :--- | :--- | :--- |
| `<stdio.h>` | `printf`, `fprintf`, `snprintf`, `puts`, `putchar` | `snprintf` returns the length it *wanted*; `>= size` means truncation |
| `<stdio.h>` | `fopen`, `fclose`, `fgets`, `fputs`, `fgetc`, `fread`, `fwrite`, `fseek`, `ftell`, `fflush`, `perror`, `tmpfile` | `fopen` returns `NULL` on failure; `fgetc` returns `int` so it can return `EOF` |
| `<stdlib.h>` | `malloc`, `calloc`, `realloc`, `free` | always check for `NULL`; `calloc` zeroes and checks `n * size` for overflow |
| `<stdlib.h>` | `strtol`, `strtoul`, `strtod`, `qsort`, `bsearch`, `abs`, `exit`, `atexit`, `getenv` | prefer `strtol` over `atoi` (it reports errors) |
| `<string.h>` | `strlen`, `strcmp`, `strncmp`, `strchr`, `strrchr`, `strstr`, `strtok` | `strtok` modifies its input and is not thread-safe |
| `<string.h>` | `memcpy`, `memmove`, `memset`, `memcmp` | `memcpy` must not overlap; use `memmove` when it might |
| `<string.h>` | `strcpy`, `strcat`, `strncpy` | dangerous: no bounds or (for `strncpy`) no guaranteed `'\0'`; prefer `snprintf` |
| `<ctype.h>` | `isalpha`, `isdigit`, `isspace`, `isalnum`, `toupper`, `tolower` | pass `(unsigned char)c`, never a plain negative `char` |
| `<errno.h>` | `errno`, `ENOENT`, `ERANGE`, `EINVAL` | only meaningful right after a function reported failure; `strerror(errno)` gives text |
| `<assert.h>` | `assert(cond)` | for programmer errors; removed when `NDEBUG` is defined |
| `<math.h>` | `sqrt`, `pow`, `fabs`, `floor`, `ceil`, `round` | link with `-lm` |
| `<stdint.h>` / `<inttypes.h>` | `int32_t`, `uint64_t`, `SIZE_MAX`, `PRId64` | exact-width types and their printf macros |
| `<stdarg.h>` | `va_list`, `va_start`, `va_arg`, `va_end`, `vfprintf` | variadic functions |
| `<pthread.h>` | `pthread_create`, `pthread_join`, `pthread_mutex_lock`, `pthread_cond_wait` | compile with `-pthread`; functions return an error number, not `-1` |
| `<stdatomic.h>` | `atomic_int`, `atomic_fetch_add`, `atomic_load`, `atomic_store` | lock-free shared counters and flags |

## Memory Rules

1.  Every `malloc`/`calloc`/`realloc` must be checked for `NULL` and matched by exactly one `free`.
2.  Use the `sizeof *ptr` idiom: `int *a = malloc(n * sizeof *a);` stays correct if the type changes.
3.  Grow with a temporary: `tmp = realloc(p, new_size); if (!tmp) { /* p is still valid */ } else p = tmp;`
4.  After `free(p)`, set `p = NULL`. `free(NULL)` is a safe no-op; freeing twice is not.
5.  Never return the address of a local variable: its storage dies when the function returns.
6.  Never read uninitialised memory; `malloc` memory is garbage, `calloc` memory is zero.
7.  Stay in bounds: valid indexes are `0 .. n-1`. A pointer one past the end may be computed but not dereferenced.
8.  Strings need `strlen(s) + 1` bytes: the `'\0'` terminator is not optional.
9.  Check size arithmetic for overflow before allocating (`if (n > SIZE_MAX / size) fail;`).
10. Document who owns (and therefore frees) every pointer that crosses a function boundary.

| Storage | Where | Lifetime | Example |
| :--- | :--- | :--- | :--- |
| automatic | stack | until the enclosing block ends | `int x;` inside a function |
| static | `.data` / `.bss` | the whole program run | globals, `static int count;` |
| allocated | heap | from `malloc` until `free` | `malloc(100)` |
| read-only | `.rodata` | the whole program; writing is UB | `"string literal"` |
| thread | per-thread storage | until the thread ends | `_Thread_local int id;` |

## Undefined Behaviour to Never Write

Signed integer overflow; division or `%` by zero; `INT_MIN / -1`; shifting by a negative amount or by `>=` the type's width; left-shifting a negative value; reading or writing out of bounds; dereferencing `NULL` or a dangling pointer; use-after-free and double free; reading an uninitialised variable; modifying a string literal; modifying a variable twice without a sequence point (`i = i++`); data races between threads; accessing an object through an incompatible pointer type (strict aliasing; use `memcpy` instead); falling off the end of a non-`void` function whose value is used; passing a negative `char` to `<ctype.h>` functions.

## Preprocessor Quick Reference

```c
#include <header.h>            // system header      #include "mine.h"   // project header
#define BUF_SIZE 256           // object-like macro
#define SQUARE(x) ((x) * (x))  // parenthesise every argument AND the whole body
#define SWAP(a, b) do { int t_ = (a); (a) = (b); (b) = t_; } while (0)
#define STR(x) #x              // stringify:   STR(abc) -> "abc"
#define CAT(a, b) a##b         // token paste: CAT(var, 1) -> var1
#ifndef MY_HEADER_H            // include guard: top of every header
#define MY_HEADER_H
/* ... */
#endif
#if defined(DEBUG) && DEBUG > 1   /* ... */   #elif   #else   #endif
_Static_assert(sizeof(int) == 4, "this code assumes 32-bit int");
__FILE__  __LINE__  __func__  __STDC_VERSION__ (201710L for C17)
```

## gcc / clang Flags

| Flag | Purpose |
| :--- | :--- |
| `-std=c17` | strict ISO C17 |
| `-Wall -Wextra -Wpedantic` | the essential warning set |
| `-Werror` | turn warnings into errors (use in CI) |
| `-Wshadow -Wconversion -Wcast-qual -Wformat=2` | stricter optional warnings |
| `-O0` / `-O2` / `-O3` / `-Os` | no optimisation (debugging) / standard release / aggressive / small code |
| `-g` | debug symbols for gdb and sanitizer reports |
| `-fsanitize=address,undefined` | AddressSanitizer + UndefinedBehaviorSanitizer (add `-fno-omit-frame-pointer`) |
| `-fsanitize=thread` | ThreadSanitizer (data races); not combinable with ASan |
| `-fanalyzer` | gcc static analyser |
| `-E` / `-S` / `-c` | stop after preprocessing / compiling to assembly / assembling to `.o` |
| `-o name` | output file name |
| `-I dir` | add a header search directory |
| `-L dir` / `-lname` | add a library search directory / link `libname` (e.g. `-lm`) |
| `-pthread` | compile and link with POSIX threads |
| `-DNAME=value` | define a macro from the command line (e.g. `-DNDEBUG`) |
| `-MMD -MP` | write `.d` dependency files for Make |
| `-fstack-protector-strong -D_FORTIFY_SOURCE=2` | hardening against stack smashing and unsafe libc calls (needs `-O1`+) |

## GDB in Ten Commands

`b main` set breakpoint · `r` run · `n` next line · `s` step into · `finish` run to return · `c` continue · `p expr` print · `bt` backtrace · `info locals` local variables · `watch var` stop on change
