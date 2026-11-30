/* -----------------------------------------------------------------------------
 * 13_function_pointers.c - Passing Behaviour Around
 *
 * Concept: Functions have addresses too. A function pointer stores such an
 *          address, so code can be chosen at runtime: callbacks, comparators
 *          for qsort/bsearch, dispatch tables, state machines and
 *          object-oriented "interfaces" (vtables) in plain C.
 * Use Case: Sorting with custom rules, event handlers, plugin systems,
 *          interpreters (opcode tables), device drivers (the Linux kernel's
 *          `struct file_operations` is a struct of function pointers).
 *
 * Build & run:
 *   gcc -std=c17 -Wall -Wextra -Wpedantic -O2 -g src/13_function_pointers.c -o 13_fnptr
 *   ./13_fnptr
 * -----------------------------------------------------------------------------
 */

#include <stdio.h>    // printf, puts
#include <stdlib.h>   // qsort, bsearch, EXIT_SUCCESS
#include <string.h>   // strcmp
#include <ctype.h>    // isdigit, isalpha

// -----------------------------------------------------------------------------
// FUNCTIONS LIVE IN MEMORY
// Compiled machine code sits in the .text section of the executable, so every
// function starts at some address, exactly like the labels you `call`ed in
// the Assembly curriculum. A function's NAME, used without parentheses,
// evaluates to that address (it "decays" to a pointer, like an array name).
//
// Declaration syntax, read from the name outwards:
//     int (*op)(int, int);
//          ^^^ op is a pointer...
//               ^^^^^^^^^^ ...to a function taking (int, int)...
//     ^^^ ...returning int.
// The parentheses around *op matter: `int *op(int, int);` would declare a
// FUNCTION returning int *.
// A typedef gives the type a readable name, and every professional codebase
// uses one.
// -----------------------------------------------------------------------------
typedef int (*BinaryOp)(int, int);      // "BinaryOp" = pointer to int(int, int).
typedef int (*UnaryOp)(int);            // Pointer to int(int).

static int add(int a, int b) { return a + b; }
static int sub(int a, int b) { return a - b; }
static int mul(int a, int b) { return a * b; }
static int divide(int a, int b) { return b != 0 ? a / b : 0; }   // Guard: /0 is UB.

static void step1_basics(void)
{
    printf("\n=== STEP 1: Declaring and Calling Function Pointers ===\n");
    int (*raw)(int, int) = add;         // Raw syntax; `= &add` means the same thing.
    BinaryOp op = mul;                  // Same type, readable thanks to the typedef.

    printf("raw(2, 3)    = %d  (call through the pointer, short form)\n", raw(2, 3));
    printf("(*raw)(2, 3) = %d  (explicit dereference, identical machine code)\n", (*raw)(2, 3));
    printf("op(4, 5)     = %d\n", op(4, 5));

    op = sub;                           // Re-point at runtime: behaviour changes.
    printf("after op = sub, op(4, 5) = %d\n", op(4, 5));
    printf("op == sub? %s   op == add? %s\n", op == sub ? "yes" : "no", op == add ? "yes" : "no");

    // Industrial Note: ISO C does NOT allow converting a function pointer to
    // `void *` (code and data may live in different address spaces, e.g. on
    // Harvard-architecture microcontrollers). `printf("%p", (void *)add)` is
    // therefore non-portable, and -Wpedantic warns about it. POSIX dlsym()
    // relies on it anyway, which is why that API is POSIX-only.
}

// -----------------------------------------------------------------------------
// FUNCTION: map_in_place
// Purpose: Apply any UnaryOp to every element. The *caller* decides what
// happens to each element; map_in_place only knows how to walk an array.
// This separation of "iteration" from "action" is the essence of a callback.
// -----------------------------------------------------------------------------
static void map_in_place(int *arr, size_t n, UnaryOp fn)
{
    for (size_t i = 0; i < n; i++) {
        arr[i] = fn(arr[i]);            // Call back into the caller's function.
    }
}

// Returns how many elements satisfy the predicate (a function returning 0/1).
static size_t count_if(const int *arr, size_t n, int (*pred)(int))
{
    size_t count = 0;
    for (size_t i = 0; i < n; i++) {
        count += pred(arr[i]) ? 1u : 0u;
    }
    return count;
}

static int square(int x)  { return x * x; }
static int negate(int x)  { return -x; }
static int is_even(int x) { return x % 2 == 0; }

static void print_ints(const char *label, const int *arr, size_t n)
{
    printf("%-14s", label);
    for (size_t i = 0; i < n; i++) {
        printf(" %d", arr[i]);
    }
    putchar('\n');
}

static void step2_callbacks(void)
{
    printf("\n=== STEP 2: Callbacks - map and count_if ===\n");
    int data[] = { 1, 2, 3, 4, 5 };
    size_t n = sizeof data / sizeof data[0];
    print_ints("start:", data, n);
    map_in_place(data, n, square);
    print_ints("after square:", data, n);
    printf("even count: %zu\n", count_if(data, n, is_even));
    map_in_place(data, n, negate);
    print_ints("after negate:", data, n);
}

// -----------------------------------------------------------------------------
// qsort COMPARATORS
// qsort(base, count, size, cmp) sorts ANY array: it knows nothing about your
// element type, so it hands your comparator two `const void *` pointers to
// elements. The comparator must return <0, 0 or >0 (like strcmp).
//
// The `(a > b) - (a < b)` idiom yields exactly -1, 0 or +1 with no overflow.
// The tempting `return a - b;` is a classic interview bug: for a = INT_MIN
// and b = 1, a - b overflows a signed int, which is UNDEFINED BEHAVIOUR; in
// practice it wraps to a large positive number and sorts INT_MIN after 1.
// -----------------------------------------------------------------------------
#if 0
static int cmp_int_buggy(const void *pa, const void *pb)
{
    return *(const int *)pa - *(const int *)pb;     // Overflows for extreme values. Never.
}
#endif

static int cmp_int_asc(const void *pa, const void *pb)
{
    int a = *(const int *)pa;           // Convert the void * back to the real type.
    int b = *(const int *)pb;
    return (a > b) - (a < b);           // 1 - 0, 0 - 0 or 0 - 1.
}

static int cmp_int_desc(const void *pa, const void *pb)
{
    return cmp_int_asc(pb, pa);         // Swapping the arguments reverses the order.
}

// For an array of `const char *`, each ELEMENT is a pointer, so qsort passes
// a pointer TO that pointer. Passing pa straight to strcmp is a classic bug
// that compares the bytes of the pointers themselves as if they were text.
static int cmp_str(const void *pa, const void *pb)
{
    const char *a = *(const char *const *)pa;      // Dereference once to get the string.
    const char *b = *(const char *const *)pb;
    return strcmp(a, b);
}

typedef struct Employee {
    const char *name;
    const char *dept;
    int         salary;
} Employee;

// Multi-key comparator: department ascending, then salary descending, then
// name ascending. qsort is NOT stable (equal elements may come out in any
// order), so a final unique tie-breaker makes the result deterministic.
static int cmp_employee(const void *pa, const void *pb)
{
    const Employee *a = pa;             // void * converts implicitly in C (not C++).
    const Employee *b = pb;
    int by_dept = strcmp(a->dept, b->dept);
    if (by_dept != 0) return by_dept;
    if (a->salary != b->salary) return (b->salary > a->salary) - (b->salary < a->salary);
    return strcmp(a->name, b->name);
}

static void step3_qsort(void)
{
    printf("\n=== STEP 3: qsort with Custom Comparators ===\n");
    int nums[] = { 42, -7, 2147483647, 0, -2147483647 - 1, 13 };  // Includes INT_MAX and INT_MIN.
    size_t n = sizeof nums / sizeof nums[0];
    qsort(nums, n, sizeof nums[0], cmp_int_asc);
    print_ints("ascending:", nums, n);
    qsort(nums, n, sizeof nums[0], cmp_int_desc);
    print_ints("descending:", nums, n);

    const char *words[] = { "pear", "apple", "fig", "banana", "cherry" };
    size_t nw = sizeof words / sizeof words[0];
    qsort(words, nw, sizeof words[0], cmp_str);     // Element size = sizeof(char *).
    printf("%-14s", "strings:");
    for (size_t i = 0; i < nw; i++) printf(" %s", words[i]);
    putchar('\n');

    Employee staff[] = {
        { "Dana",  "eng",   120 }, { "Ali",   "sales", 90 }, { "Chen", "eng", 135 },
        { "Bea",   "eng",   120 }, { "Omar",  "sales", 95 }, { "Eve",  "ops", 80 },
    };
    size_t ns = sizeof staff / sizeof staff[0];
    qsort(staff, ns, sizeof staff[0], cmp_employee);
    puts("employees by dept asc, salary desc, name asc:");
    for (size_t i = 0; i < ns; i++) {
        printf("  %-5s %-5s %d\n", staff[i].dept, staff[i].name, staff[i].salary);
    }
}

static void step4_bsearch(void)
{
    printf("\n=== STEP 4: bsearch on a Sorted Array ===\n");
    // bsearch performs binary search: O(log n) comparisons, but the array
    // MUST already be sorted with the same comparator.
    const int sorted[] = { 2, 3, 5, 7, 11, 13, 17, 19, 23, 29 };
    size_t n = sizeof sorted / sizeof sorted[0];
    const int keys[] = { 13, 4 };
    for (size_t k = 0; k < 2; k++) {
        const int *hit = bsearch(&keys[k], sorted, n, sizeof sorted[0], cmp_int_asc);
        if (hit != NULL) {
            printf("found %d at index %td\n", keys[k], hit - sorted);   // %td = ptrdiff_t.
        } else {
            printf("%d is not in the array (bsearch returned NULL)\n", keys[k]);
        }
    }
}

// -----------------------------------------------------------------------------
// CALLBACKS WITH CONTEXT (void *user_data)
// C has no closures: a function cannot capture the local variables of the
// place where it was created. The standard workaround is an extra `void *`
// parameter that the library passes through untouched. The caller points it
// at whatever state the callback needs. GTK, libcurl, pthread_create and
// qsort_r all follow this pattern.
// -----------------------------------------------------------------------------
typedef void (*Visitor)(int value, void *ctx);

static void for_each(const int *arr, size_t n, Visitor visit, void *ctx)
{
    for (size_t i = 0; i < n; i++) {
        visit(arr[i], ctx);             // ctx is opaque to for_each: just passed along.
    }
}

typedef struct Stats { long sum; int min; int max; } Stats;

static void collect_stats(int value, void *ctx)
{
    Stats *s = ctx;                     // We know what we passed in, so cast back.
    s->sum += value;
    if (value < s->min) s->min = value;
    if (value > s->max) s->max = value;
}

typedef struct Threshold { int limit; int above; } Threshold;

static void count_above(int value, void *ctx)
{
    Threshold *t = ctx;
    if (value > t->limit) t->above++;
}

static void step5_context(void)
{
    printf("\n=== STEP 5: Callbacks with a void *context (C's Closures) ===\n");
    const int readings[] = { 18, 25, 31, 12, 27, 40 };
    size_t n = sizeof readings / sizeof readings[0];

    Stats s = { .sum = 0, .min = readings[0], .max = readings[0] };
    for_each(readings, n, collect_stats, &s);
    printf("sum=%ld min=%d max=%d\n", s.sum, s.min, s.max);

    Threshold t = { .limit = 26, .above = 0 };
    for_each(readings, n, count_above, &t);         // Same iterator, different state.
    printf("%d readings are above %d\n", t.above, t.limit);
}

// -----------------------------------------------------------------------------
// DISPATCH TABLES
// Instead of a long switch, store function pointers in an array indexed by
// an enum (or looked up by key). Adding an operation means adding one row.
// CPU emulators and bytecode interpreters use tables like this per opcode.
// -----------------------------------------------------------------------------
typedef enum OpCode { OP_ADD, OP_SUB, OP_MUL, OP_DIV, OP_COUNT } OpCode;

static const struct {
    char     symbol;
    BinaryOp fn;
} op_table[OP_COUNT] = {
    [OP_ADD] = { '+', add }, [OP_SUB] = { '-', sub },
    [OP_MUL] = { '*', mul }, [OP_DIV] = { '/', divide },
};

// -----------------------------------------------------------------------------
// FUNCTION: lookup_op
// Purpose: RETURN a function pointer chosen by symbol (NULL if unknown).
// Without the typedef, the same declaration reads:
//     int (*lookup_op(char symbol))(int, int)
// "lookup_op is a function taking char, returning a pointer to a function
// taking (int, int) returning int". The C library's signal() is declared
// that way: void (*signal(int sig, void (*handler)(int)))(int);
// -----------------------------------------------------------------------------
static BinaryOp lookup_op(char symbol)
{
    for (int i = 0; i < OP_COUNT; i++) {
        if (op_table[i].symbol == symbol) {
            return op_table[i].fn;
        }
    }
    return NULL;                        // Callers MUST check before calling.
}

static void step6_dispatch(void)
{
    printf("\n=== STEP 6: Dispatch Tables and Returning Function Pointers ===\n");
    for (int i = 0; i < OP_COUNT; i++) {            // Index by enum.
        printf("op_table[%d] '%c' : 84 %c 12 = %d\n",
               i, op_table[i].symbol, op_table[i].symbol, op_table[i].fn(84, 12));
    }
    const char *program = "+*-/%";                  // '%' is deliberately unsupported.
    int acc = 10;
    for (const char *p = program; *p != '\0'; p++) {
        BinaryOp fn = lookup_op(*p);                // Chosen at RUNTIME from data.
        if (fn == NULL) {
            printf("  '%c': unknown operator, skipped (calling NULL would crash)\n", *p);
            continue;
        }
        int before = acc;
        acc = fn(acc, 3);
        printf("  %d %c 3 = %d\n", before, *p, acc);
    }
}

// -----------------------------------------------------------------------------
// STATE MACHINE as a table of handlers
// Each state is a function that consumes one input character and returns the
// next state. The driver loop is three lines, and the logic for each state is
// isolated. Protocol parsers, lexers and UI flows are built this way.
// -----------------------------------------------------------------------------
typedef enum State { ST_SPACE, ST_NUMBER, ST_WORD, ST_COUNT } State;

typedef struct Scanner {
    long current;           // Number being accumulated.
    long numbers[8];        // Numbers found so far.
    int  n_numbers;
    int  n_words;
} Scanner;

typedef State (*StateHandler)(Scanner *sc, char c);

static State start_token(Scanner *sc, char c)       // Shared "what begins here?" logic.
{
    if (isdigit((unsigned char)c)) { sc->current = c - '0'; return ST_NUMBER; }
    if (isalpha((unsigned char)c)) { sc->n_words++;          return ST_WORD; }
    return ST_SPACE;                                // Spaces and punctuation separate tokens.
}

static State on_space(Scanner *sc, char c) { return start_token(sc, c); }

static State on_number(Scanner *sc, char c)
{
    if (isdigit((unsigned char)c)) {
        sc->current = sc->current * 10 + (c - '0'); // Shift left one decimal digit.
        return ST_NUMBER;
    }
    if (sc->n_numbers < 8) sc->numbers[sc->n_numbers++] = sc->current;  // Token finished.
    return start_token(sc, c);
}

static State on_word(Scanner *sc, char c)
{
    return isalpha((unsigned char)c) ? ST_WORD : start_token(sc, c);
}

static const StateHandler handlers[ST_COUNT] = {
    [ST_SPACE] = on_space, [ST_NUMBER] = on_number, [ST_WORD] = on_word,
};

static void step7_state_machine(void)
{
    printf("\n=== STEP 7: A State Machine Driven by a Handler Table ===\n");
    const char *input = "room 101 has 3 windows, 12 chairs and 2048 books";
    Scanner sc = { 0 };
    State state = ST_SPACE;
    for (const char *p = input; ; p++) {
        state = handlers[state](&sc, *p);           // Dispatch on the current state.
        if (*p == '\0') break;                      // '\0' also flushes a trailing number.
    }
    printf("input: \"%s\"\n", input);
    printf("words=%d numbers=%d:", sc.n_words, sc.n_numbers);
    for (int i = 0; i < sc.n_numbers; i++) printf(" %ld", sc.numbers[i]);
    putchar('\n');
}

// -----------------------------------------------------------------------------
// INTERFACES / VTABLES in C
// A struct of function pointers describes WHAT an object can do; each
// concrete type supplies its own implementations. This is how C++ virtual
// functions are implemented under the hood (one hidden vtable pointer per
// object), and how the Linux kernel abstracts filesystems and drivers.
// -----------------------------------------------------------------------------
typedef struct Shape Shape;

typedef struct ShapeOps {
    const char *(*name)(void);
    double      (*area)(const Shape *self);     // `self` plays the role of `this`.
} ShapeOps;

struct Shape {
    const ShapeOps *ops;    // Shared, read-only table: one per TYPE, not per object.
    double a, b;            // Radius, or width and height.
};

static const char *circle_name(void) { return "circle"; }
static double circle_area(const Shape *s) { return 3.14159265358979 * s->a * s->a; }
static const char *rect_name(void) { return "rectangle"; }
static double rect_area(const Shape *s) { return s->a * s->b; }

static const ShapeOps circle_ops = { circle_name, circle_area };
static const ShapeOps rect_ops   = { rect_name, rect_area };

static void step8_vtables(void)
{
    printf("\n=== STEP 8: Function Pointers in Structs (Interfaces / vtables) ===\n");
    const Shape shapes[] = {
        { &circle_ops, 1.5, 0.0 }, { &rect_ops, 3.0, 4.0 }, { &circle_ops, 0.5, 0.0 },
    };
    double total = 0.0;
    for (size_t i = 0; i < sizeof shapes / sizeof shapes[0]; i++) {
        const Shape *s = &shapes[i];
        double area = s->ops->area(s);          // "Virtual call": code chosen by the object.
        total += area;
        printf("%-9s area = %6.2f\n", s->ops->name(), area);
    }
    printf("total area = %.2f\n", total);
}

int main(void)
{
    step1_basics();
    step2_callbacks();
    step3_qsort();
    step4_bsearch();
    step5_context();
    step6_dispatch();
    step7_state_machine();
    step8_vtables();
    return EXIT_SUCCESS;
}

// -----------------------------------------------------------------------------
// TRY IT YOURSELF
// 1. Add OP_MOD with symbol '%' to the dispatch table; the skipped step in
//    the program now runs, and nothing else needs to change.
// 2. Write a `square` Shape type (one side length) with its own ShapeOps.
// 3. Make for_each stop early when the visitor returns non-zero (a common
//    "visitor with cancel" design).
// 4. Compile with -O2 -S and look for `call *` (an indirect call) in the
//    assembly of step8_vtables. Sometimes the optimiser "devirtualises" it.
// -----------------------------------------------------------------------------
