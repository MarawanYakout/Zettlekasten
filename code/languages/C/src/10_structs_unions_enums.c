/* -----------------------------------------------------------------------------
 * 10_structs_unions_enums.c - Building Your Own Data Types
 *
 * Concept: Grouping data with struct, sharing storage with union, naming
 *          constants with enum, and how the compiler lays all of them out in
 *          memory (padding, alignment, bitfields, flexible array members).
 * Use Case: Every real program models things: a network packet, a player in
 *          a game, a row in a database, a token in a parser. Structs are how
 *          C describes those things, and their memory layout decides how fast
 *          and how compact your program is.
 *
 * Build & run:
 *   gcc -std=c17 -Wall -Wextra -Wpedantic -O2 -g src/10_structs_unions_enums.c -o 10_structs
 *   ./10_structs
 * -----------------------------------------------------------------------------
 */

#include <stdio.h>    // printf, puts
#include <stdlib.h>   // malloc, free, EXIT_SUCCESS
#include <string.h>   // memcpy, strlen, strcpy
#include <stddef.h>   // offsetof(type, member), size_t
#include <stdint.h>   // uint8_t, uint32_t: exact-width integers

// -----------------------------------------------------------------------------
// STRUCT DEFINITIONS (file scope so every step can use them)
// A struct is a *blueprint*: defining it allocates no memory. Memory is only
// reserved when you declare a variable of that type.
// -----------------------------------------------------------------------------
struct Point {          // "struct Point" is the full type name (the "tag" is Point).
    int x;              // Members are laid out in memory in declaration order.
    int y;              // Each member has its own name and type.
};                      // The semicolon after the brace is mandatory.

// typedef creates an ALIAS so you can write `Rect` instead of `struct Rect`.
// Industrial Note: style guides disagree. The Linux kernel forbids typedef'ing
// structs ("struct" tells the reader it is a compound type); most application
// code and libraries (SDL, SQLite) typedef everything. Pick one per project.
// Avoid the `_t` suffix for your own types: POSIX reserves it (size_t, pid_t).
typedef struct Rect {
    struct Point top_left;      // Structs can contain other structs (nesting).
    int width;
    int height;
} Rect;                         // Tag and alias may share the same name.

typedef struct Person {
    char *name;                 // A POINTER to text living elsewhere (the heap).
    int   age;
} Person;

// -----------------------------------------------------------------------------
// FUNCTION: rect_area
// Purpose: Shows the `->` operator. `r->width` is shorthand for `(*r).width`:
// follow the pointer, then select the member. The parentheses are needed in
// the long form because `.` binds tighter than `*`.
// Taking `const Rect *` means "I only read it": we pass 8 bytes (an address)
// instead of copying the whole struct, and the compiler forbids writes.
// -----------------------------------------------------------------------------
static int rect_area(const Rect *r)
{
    return r->width * r->height;        // Same as (*r).width * (*r).height
}

// -----------------------------------------------------------------------------
// FUNCTION: rect_moved
// Purpose: Structs can be passed AND returned by value. The caller receives
// a fresh copy; the original argument is untouched. For small structs this is
// cheap: on x86-64 a struct of <= 16 bytes is returned in registers (rax:rdx).
// -----------------------------------------------------------------------------
static Rect rect_moved(Rect r, int dx, int dy)
{
    r.top_left.x += dx;                 // Modifies our LOCAL copy only.
    r.top_left.y += dy;
    return r;                           // Copied back out to the caller.
}

static void step1_struct_basics(void)
{
    printf("\n=== STEP 1: Struct Basics, `.` and `->` ===\n");

    // -------------------------------------------------------------------------
    // STEP 1: Declaring, initialising and accessing members
    // Use `.` on a struct VALUE, and `->` on a POINTER to a struct.
    // -------------------------------------------------------------------------
    struct Point p = { 3, 4 };                  // Positional initialiser: x=3, y=4.
    p.x = 10;                                   // Dot operator writes one member.
    printf("p = (%d, %d), sizeof(struct Point) = %zu bytes\n", p.x, p.y, sizeof p);

    Rect r = { { 0, 0 }, 5, 2 };                // Nested braces for the nested struct.
    Rect *rp = &r;                              // Pointer to the struct.
    rp->width = 6;                              // Write through the pointer.
    printf("r is %dx%d, area via pointer = %d\n", r.width, (*rp).height, rect_area(rp));

    Rect moved = rect_moved(r, 7, 1);           // r itself is NOT changed.
    printf("original top_left=(%d,%d)  moved copy top_left=(%d,%d)\n",
           r.top_left.x, r.top_left.y, moved.top_left.x, moved.top_left.y);
}

static void step2_initializers(void)
{
    printf("\n=== STEP 2: Designated Initializers and Compound Literals ===\n");

    // -------------------------------------------------------------------------
    // STEP 2: Designated initialisers (C99)
    // `.member = value` names each field, so the code survives reordering of
    // the struct and documents itself. Any member you do NOT mention is set
    // to zero (0, 0.0 or NULL). That rule makes `= {0}` the idiomatic way to
    // zero an entire struct.
    // Industrial Note: an uninitialised local struct holds garbage. Reading
    // it is a classic bug; `= {0}` costs almost nothing and prevents it.
    // -------------------------------------------------------------------------
    Rect r = { .width = 8, .height = 3 };       // top_left is zero-filled automatically.
    printf("designated: top_left=(%d,%d) width=%d height=%d\n",
           r.top_left.x, r.top_left.y, r.width, r.height);

    Rect zeroed = { 0 };                        // Every member becomes 0.
    printf("zeroed:     width=%d height=%d\n", zeroed.width, zeroed.height);

    // Designators also work for arrays: unnamed elements become 0.
    int sparse[6] = { [1] = 10, [4] = 40 };
    printf("sparse array: %d %d %d %d %d %d\n",
           sparse[0], sparse[1], sparse[2], sparse[3], sparse[4], sparse[5]);

    // -------------------------------------------------------------------------
    // Compound literals (C99): `(Type){ ... }` creates an unnamed object on
    // the spot. Handy for passing a temporary struct to a function without
    // declaring a variable. Its lifetime is the enclosing block.
    // -------------------------------------------------------------------------
    int area = rect_area(&(Rect){ .width = 4, .height = 5 });
    printf("area of a compound literal rect = %d\n", area);

    struct Point p;
    p = (struct Point){ .y = 9 };               // Re-assign every member at once; x becomes 0.
    printf("p reassigned by compound literal = (%d, %d)\n", p.x, p.y);
}

static void step3_nested_and_arrays(void)
{
    printf("\n=== STEP 3: Nested Structs and Arrays of Structs ===\n");

    // -------------------------------------------------------------------------
    // STEP 3: An array of structs is one contiguous block of memory:
    // [x0 y0][x1 y1][x2 y2]... This "array of structs" (AoS) layout is cache
    // friendly when you use all fields of each element together.
    // -------------------------------------------------------------------------
    struct Point path[] = { { 0, 0 }, { 3, 4 }, { 6, 8 } };
    size_t count = sizeof path / sizeof path[0];        // 24 bytes / 8 bytes = 3 elements.

    int total_dx = 0;
    for (size_t i = 1; i < count; i++) {
        total_dx += path[i].x - path[i - 1].x;          // Index first, then pick the member.
    }
    printf("path has %zu points, total x travelled = %d\n", count, total_dx);

    Rect boxes[2] = {
        { .top_left = { .x = 1, .y = 1 }, .width = 2, .height = 2 },
        { .top_left.x = 5, .width = 1, .height = 7 },   // Nested designator: .top_left.x
    };
    for (size_t i = 0; i < 2; i++) {
        printf("box[%zu] at (%d,%d) area=%d\n", i,
               boxes[i].top_left.x, boxes[i].top_left.y, rect_area(&boxes[i]));
    }
}

// -----------------------------------------------------------------------------
// FUNCTION: person_deep_copy
// Purpose: Produce an independent copy of a Person, including its own copy of
// the name string. Returns 0 on success, -1 if memory ran out.
// -----------------------------------------------------------------------------
static int person_deep_copy(Person *dst, const Person *src)
{
    size_t len = strlen(src->name) + 1;         // +1 for the '\0' terminator.
    char *copy = malloc(len);
    if (copy == NULL) {
        return -1;                              // Always check malloc (lesson 09).
    }
    memcpy(copy, src->name, len);
    dst->name = copy;                           // dst now OWNS its own buffer.
    dst->age  = src->age;
    return 0;
}

static void step4_copy_semantics(void)
{
    printf("\n=== STEP 4: Assignment Copies Bytes (Shallow Copy Pitfall) ===\n");

    // -------------------------------------------------------------------------
    // STEP 4: `b = a;` copies every byte of the struct (like memcpy). For
    // plain values that is exactly what you want. But if a member is a
    // POINTER, only the address is copied: both structs now point at the SAME
    // buffer. This is a "shallow copy".
    // Industrial Note: shallow copies cause double-free crashes (both owners
    // call free on one buffer) and spooky action at a distance. Decide who
    // OWNS each pointer and write an explicit deep-copy function when needed.
    // -------------------------------------------------------------------------
    char *heap_name = malloc(6);
    if (heap_name == NULL) {
        return;
    }
    strcpy(heap_name, "Alice");                 // Safe: 5 letters + '\0' fit in 6 bytes.

    Person original = { .name = heap_name, .age = 30 };
    Person shallow  = original;                 // Copies the POINTER, not the text.
    shallow.age = 99;                           // Independent: ints are copied by value.
    shallow.name[0] = 'M';                      // Shared: writes into Alice's buffer!

    printf("after editing the shallow copy: original = {%s, %d}\n", original.name, original.age);
    printf("same buffer? %s\n", original.name == shallow.name ? "yes (shallow)" : "no");

    Person deep;
    if (person_deep_copy(&deep, &original) == 0) {
        deep.name[0] = 'A';                     // Only the deep copy changes.
        printf("deep copy = {%s, %d}, original still = {%s, %d}\n",
               deep.name, deep.age, original.name, original.age);
        free(deep.name);                        // deep owns its buffer, so it frees it.
    }
    free(heap_name);                            // Free the shared buffer exactly ONCE.
    // Do NOT also free(shallow.name): it is the same address -> double free.
}

// -----------------------------------------------------------------------------
// PADDING AND ALIGNMENT
// CPUs load data fastest (and some CPUs ONLY) when a value of size N starts
// at an address that is a multiple of N: an int at a multiple of 4, a double
// at a multiple of 8. This is its *alignment*. To honour it, the compiler
// inserts invisible *padding bytes* between members and at the end of the
// struct (so that every element of an array of structs is aligned too).
// -----------------------------------------------------------------------------
struct Padded {         // Members in a careless order.
    char   tag;         // offset 0, then 7 padding bytes so `value` is 8-aligned
    double value;       // offset 8
    char   flag;        // offset 16, then 3 padding bytes so `count` is 4-aligned
    int    count;       // offset 20; total 24 bytes (already a multiple of 8)
};

struct Reordered {      // Same members, largest alignment first.
    double value;       // offset 0
    int    count;       // offset 8
    char   tag;         // offset 12
    char   flag;        // offset 13, then 2 tail padding bytes -> 16 total
};

static void step5_padding_alignment(void)
{
    printf("\n=== STEP 5: Padding and Alignment ===\n");

    printf("alignment: char=%zu int=%zu double=%zu\n",
           _Alignof(char), _Alignof(int), _Alignof(double)); // C11 keyword (alignof in <stdalign.h>)

    // offsetof(type, member) from <stddef.h> gives a member's byte offset.
    printf("struct Padded    (size %2zu): tag@%zu value@%zu flag@%zu count@%zu\n",
           sizeof(struct Padded), offsetof(struct Padded, tag), offsetof(struct Padded, value),
           offsetof(struct Padded, flag), offsetof(struct Padded, count));
    printf("struct Reordered (size %2zu): value@%zu count@%zu tag@%zu flag@%zu\n",
           sizeof(struct Reordered), offsetof(struct Reordered, value),
           offsetof(struct Reordered, count), offsetof(struct Reordered, tag),
           offsetof(struct Reordered, flag));
    printf("useful bytes = %zu; reordering saved %zu bytes per element (%zu KiB per million)\n",
           sizeof(char) * 2 + sizeof(int) + sizeof(double),
           sizeof(struct Padded) - sizeof(struct Reordered),
           (sizeof(struct Padded) - sizeof(struct Reordered)) * 1000000 / 1024);

    // -------------------------------------------------------------------------
    // Industrial Note: Why NOT to compare structs with memcmp.
    // Padding bytes have unspecified values (whatever was in memory before).
    // Two structs with identical members can therefore differ in their
    // padding, and memcmp(&a, &b, sizeof a) would wrongly say "different".
    // C has no `==` for structs on purpose; compare member by member, as
    // below. (The same padding garbage can leak secrets when you fwrite a
    // struct to a file or send it over a socket.)
    // -------------------------------------------------------------------------
    struct Padded a = { .tag = 'x', .value = 1.5, .flag = 1, .count = 7 };
    struct Padded b = a;
    int equal = a.tag == b.tag && a.value == b.value && a.flag == b.flag && a.count == b.count;
    printf("member-wise comparison says equal = %d\n", equal);
}

// -----------------------------------------------------------------------------
// FLEXIBLE ARRAY MEMBER (C99)
// The LAST member may be an array with no size: `char text[];`. It occupies no
// space in sizeof, and you allocate the header and the payload in ONE malloc.
// One allocation = one free, better cache locality, no second pointer hop.
// Used everywhere: network packets, the Linux kernel, string libraries.
// -----------------------------------------------------------------------------
typedef struct Message {
    size_t length;          // How many characters are in text (excluding '\0').
    char   text[];          // Must be last; sizeof(Message) does not include it.
} Message;

static Message *message_new(const char *s)
{
    size_t len = strlen(s);
    Message *m = malloc(sizeof *m + len + 1);   // Header + payload + terminator.
    if (m == NULL) {
        return NULL;
    }
    m->length = len;
    memcpy(m->text, s, len + 1);                // Copy including the '\0'.
    return m;
}

static void step6_flexible_array(void)
{
    printf("\n=== STEP 6: Flexible Array Members ===\n");
    Message *m = message_new("one allocation holds header and payload");
    if (m == NULL) {
        return;
    }
    printf("sizeof(Message) = %zu (header only), length = %zu\n", sizeof(Message), m->length);
    printf("text = \"%s\"\n", m->text);
    free(m);                                    // A single free releases everything.
}

static void step7_unions(void)
{
    printf("\n=== STEP 7: Unions and Type Punning ===\n");

    // -------------------------------------------------------------------------
    // STEP 7: A union looks like a struct, but ALL members start at offset 0
    // and share the same bytes. Its size is that of the largest member
    // (rounded up for alignment). Only one member is meaningful at a time.
    // -------------------------------------------------------------------------
    union Number {
        uint32_t bits;
        float    real;
        uint8_t  bytes[4];
    };
    printf("sizeof(union Number) = %zu (largest member is 4 bytes)\n", sizeof(union Number));

    // Type punning: write one member, read another, to see the raw bits.
    // C (C99 TC3 and later) explicitly allows this through a union; C++ does
    // NOT (it is undefined behaviour there).
    union Number n = { .real = 1.0f };
    printf("1.0f as IEEE-754 bits = 0x%08X\n", (unsigned)n.bits);  // 0x3F800000
    printf("bytes in memory order = %02X %02X %02X %02X (x86 is little-endian)\n",
           n.bytes[0], n.bytes[1], n.bytes[2], n.bytes[3]);

    // The portable alternative that works in C AND C++: memcpy. Compilers
    // optimise this into a single register move, so it costs nothing.
    // Casting `*(uint32_t *)&f` instead violates the "strict aliasing" rule
    // and is undefined behaviour; never do it.
    float f = -2.5f;
    uint32_t bits;
    memcpy(&bits, &f, sizeof bits);
    printf("-2.5f via memcpy      = 0x%08X (sign bit set)\n", (unsigned)bits);
}

// -----------------------------------------------------------------------------
// TAGGED UNION ("variant", "sum type")
// A union does not remember which member is active, so we pair it with an enum
// "tag" that does. This is how interpreters (Lua, CPython) store dynamically
// typed values, and how the capstone in lesson 20 stores syntax-tree nodes.
// -----------------------------------------------------------------------------
typedef enum ValueKind { VAL_INT, VAL_DOUBLE, VAL_TEXT } ValueKind;

typedef struct Value {
    ValueKind kind;             // Which union member is valid right now.
    union {
        long        i;
        double      d;
        const char *text;
    } as;                       // Named member: access as v.as.i (C11 also allows anonymous unions).
} Value;

static void value_print(const Value *v)
{
    switch (v->kind) {          // Always switch on the tag before touching the union.
    case VAL_INT:    printf("int(%ld)\n", v->as.i);        break;
    case VAL_DOUBLE: printf("double(%.2f)\n", v->as.d);    break;
    case VAL_TEXT:   printf("text(\"%s\")\n", v->as.text); break;
    }                           // No default: -Wswitch warns if a new kind is added and not handled.
}

static void step8_tagged_union(void)
{
    printf("\n=== STEP 8: Tagged Unions ===\n");
    Value values[] = {
        { .kind = VAL_INT,    .as.i = 42 },
        { .kind = VAL_DOUBLE, .as.d = 3.14159 },
        { .kind = VAL_TEXT,   .as.text = "hello" },
    };
    for (size_t i = 0; i < sizeof values / sizeof values[0]; i++) {
        printf("values[%zu] = ", i);
        value_print(&values[i]);
    }
    printf("sizeof(Value) = %zu (4-byte tag + 4 padding + 8-byte union)\n", sizeof(Value));
}

// -----------------------------------------------------------------------------
// ENUMS
// An enum gives names to integer constants. Values start at 0 and count up
// unless you assign them explicitly. A trailing *_COUNT member automatically
// equals the number of real members: perfect for sizing lookup tables.
// -----------------------------------------------------------------------------
enum Color { COLOR_RED, COLOR_GREEN, COLOR_BLUE, COLOR_COUNT };

enum HttpStatus { HTTP_OK = 200, HTTP_NOT_FOUND = 404, HTTP_TEAPOT = 418 };

static const char *const color_names[COLOR_COUNT] = {  // Table sized by the sentinel.
    [COLOR_RED] = "red", [COLOR_GREEN] = "green", [COLOR_BLUE] = "blue",
};

static void step9_enums(void)
{
    printf("\n=== STEP 9: Enums ===\n");
    for (int c = 0; c < COLOR_COUNT; c++) {     // The sentinel bounds the loop.
        printf("color %d = %s\n", c, color_names[c]);
    }
    printf("HTTP_NOT_FOUND = %d, sizeof(enum HttpStatus) = %zu (int-sized)\n",
           HTTP_NOT_FOUND, sizeof(enum HttpStatus));

    // Industrial Note: C enums are NOT type safe. They are plain ints, so the
    // compiler happily accepts nonsense like the line below. Always validate
    // enum values that come from outside (files, network) before indexing a
    // table with them, or you read out of bounds.
    enum Color oops = (enum Color)HTTP_TEAPOT;   // Compiles fine; 418 is not a color.
    printf("an enum Color holding %d is %s\n", (int)oops,
           ((int)oops >= 0 && oops < COLOR_COUNT) ? "valid" : "INVALID (caught by range check)");
}

// -----------------------------------------------------------------------------
// BITFIELDS
// `unsigned int mode : 2;` asks for a member that is exactly 2 bits wide, so
// several tiny fields share one machine word. Typical for hardware registers
// and compact flag sets.
// Industrial Note: bit ORDER, padding and straddling are implementation-
// defined (they differ between compilers and endianness). Never use bitfields
// to describe a file format or network packet; use explicit masks and shifts
// (lesson 14) instead. You also cannot take the address of a bitfield.
// -----------------------------------------------------------------------------
typedef struct StatusReg {
    unsigned int enabled  : 1;      // 0..1
    unsigned int mode     : 2;      // 0..3
    unsigned int error    : 1;      // 0..1
    unsigned int channel  : 4;      // 0..15
    unsigned int reserved : 24;     // Fill the rest of the 32-bit word.
} StatusReg;

static void step10_bitfields(void)
{
    printf("\n=== STEP 10: Bitfields ===\n");
    StatusReg reg = { .enabled = 1, .mode = 2, .channel = 9 };
    printf("sizeof(StatusReg) = %zu bytes for 8 bits of flags + reserved\n", sizeof reg);
    printf("enabled=%u mode=%u error=%u channel=%u\n",
           reg.enabled, reg.mode, reg.error, reg.channel);

    // Unsigned bitfields wrap modulo 2^width, silently, just like unsigned ints.
    unsigned int requested = 5;                 // Needs 3 bits, but mode has only 2.
    reg.mode = requested;                       // Stored as 5 mod 4 = 1: data silently lost!
    printf("assigned 5 to a 2-bit field, read back %u (validate ranges first!)\n", reg.mode);
}

int main(void)
{
    step1_struct_basics();
    step2_initializers();
    step3_nested_and_arrays();
    step4_copy_semantics();
    step5_padding_alignment();
    step6_flexible_array();
    step7_unions();
    step8_tagged_union();
    step9_enums();
    step10_bitfields();
    return EXIT_SUCCESS;
}

// -----------------------------------------------------------------------------
// TRY IT YOURSELF
// 1. Add a `char middle;` between `value` and `count` in struct Reordered and
//    predict the new size before printing it.
// 2. Add VAL_BOOL to ValueKind without updating value_print and read the
//    -Wswitch warning: this is why we avoid `default:` on enum switches.
// 3. Run `pahole` (from the dwarves package) on a -g build to see every
//    padding hole the compiler inserted.
// 4. Write `bool rect_equal(const Rect *a, const Rect *b)` comparing members.
// -----------------------------------------------------------------------------
