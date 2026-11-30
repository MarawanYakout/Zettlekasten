/* -----------------------------------------------------------------------------
 * 14_bit_manipulation.c - Thinking in Bits
 *
 * Concept: Binary and hexadecimal notation, the bitwise operators
 *          (& | ^ ~ << >>), masks, flags, packed bit fields, classic bit
 *          tricks (popcount, power-of-two tests, alignment), endianness,
 *          portable serialization and bitsets.
 * Use Case: Device drivers and hardware registers, network protocols and file
 *          formats, permission flags, compression, hashing, graphics (pixel
 *          formats) and memory-efficient sets. Bit tricks are also a staple
 *          of systems-programming interviews.
 *
 * Build & run:
 *   gcc -std=c17 -Wall -Wextra -Wpedantic -O2 -g src/14_bit_manipulation.c -o 14_bits
 *   ./14_bits
 * -----------------------------------------------------------------------------
 */

#include <stdio.h>    // printf, putchar
#include <stdlib.h>   // EXIT_SUCCESS
#include <stdint.h>   // uint8_t, uint16_t, uint32_t, uint64_t, UINT32_C
#include <inttypes.h> // PRIu32, PRIX32: portable printf specifiers for fixed-width types
#include <stdbool.h>  // bool, true, false
#include <string.h>   // memcpy

// -----------------------------------------------------------------------------
// FUNCTION: print_bits
// Purpose: Print the lowest `width` bits of `value` as 0/1 digits, grouped in
//          nibbles (4 bits) so they line up with hexadecimal digits.
//
// How it works: (value >> i) moves bit number i down to position 0, and
// `& 1u` throws away every other bit, leaving exactly 0 or 1. We walk from
// the most significant bit (left) to the least significant bit (right),
// because that is how humans write numbers.
// -----------------------------------------------------------------------------
static void print_bits(const char *label, uint32_t value, int width)
{
    printf("%-22s ", label);                          // Left-aligned label column.
    for (int i = width - 1; i >= 0; i--) {            // MSB first, LSB last.
        putchar(((value >> i) & 1u) ? '1' : '0');     // Isolate bit i.
        if (i % 4 == 0 && i != 0) {                   // Every 4 bits = 1 hex digit,
            putchar('_');                             // so a separator aids reading.
        }
    }
    printf("  = 0x%0*" PRIX32 " = %" PRIu32 "\n",     // %0*X: zero-padded hex, width from arg.
           (width + 3) / 4, value, value);            // Hex digits needed = ceil(width / 4).
}

// -----------------------------------------------------------------------------
// STEP 1: Binary and Hexadecimal Refresher
// Memory stores everything as bits (0 or 1). 8 bits = 1 byte.
// A number like 13 is 8 + 4 + 1 = 1101 in binary (base 2).
// Hexadecimal (base 16, digits 0-9 and A-F) is the programmer's shorthand:
// each hex digit stands for exactly 4 bits, so 0xA5 = 1010 0101.
// C17 has no standard binary literal (0b1010 is a GNU extension that C23
// finally standardised), so we write bit patterns in hex.
// -----------------------------------------------------------------------------
static void step1_binary_refresher(void)
{
    printf("\n=== STEP 1: Binary and Hexadecimal Refresher ===\n");
    print_bits("13 (8+4+1)", 13u, 8);                 // 0000_1101
    print_bits("0xA5", 0xA5u, 8);                     // A=1010, 5=0101
    print_bits("255 = 0xFF (all ones)", 0xFFu, 8);    // Largest value in one byte.
    print_bits("0x8000 (bit 15 only)", 0x8000u, 16);  // A single bit set = a power of two.
    printf("Bit n has the value 2^n: bit 0 = 1, bit 3 = %u, bit 7 = %u\n", 1u << 3, 1u << 7);
}

// -----------------------------------------------------------------------------
// STEP 2: The Six Bitwise Operators
//   a & b   AND : 1 only where BOTH bits are 1   -> keeps bits (masking)
//   a | b   OR  : 1 where EITHER bit is 1        -> sets bits
//   a ^ b   XOR : 1 where the bits DIFFER        -> toggles bits
//   ~a      NOT : flips every bit                -> builds inverted masks
//   a << n  shift left : moves bits up, zeros enter on the right (x * 2^n)
//   a >> n  shift right: moves bits down (unsigned: zeros enter; x / 2^n)
// Do not confuse them with the LOGICAL operators &&, ||, ! which treat the
// whole value as true/false and short-circuit. (6 & 1) is 0 but (6 && 1) is 1.
// -----------------------------------------------------------------------------
static void step2_operators(void)
{
    printf("\n=== STEP 2: The Six Bitwise Operators ===\n");
    printf(" a b | a&b a|b a^b\n");                    // The classic truth table.
    for (unsigned a = 0; a <= 1; a++) {
        for (unsigned b = 0; b <= 1; b++) {
            printf(" %u %u |  %u   %u   %u\n", a, b, a & b, a | b, a ^ b);
        }
    }

    uint8_t a = 0xCA;                                 // 1100_1010
    uint8_t b = 0xF0;                                 // 1111_0000 (a "mask" of the top nibble)
    print_bits("a", a, 8);
    print_bits("b", b, 8);
    print_bits("a & b (keep top)", a & b, 8);         // Only bits set in both survive.
    print_bits("a | b (force top on)", a | b, 8);     // Bits from either survive.
    print_bits("a ^ b (flip top)", a ^ b, 8);         // b's 1-bits flip a's bits.

    // Industrial Note: INTEGER PROMOTION strikes here. Before ~ is applied,
    // the uint8_t is promoted to int (32 bits), so ~a is the int 0xFFFFFF35,
    // which is the negative number -203, not the byte 0x35. Cast (or mask)
    // the result back to the width you actually want.
    printf("~a as int            = %d   (promoted to int, all upper bits flipped too!)\n", ~a);
    print_bits("(uint8_t)~a", (uint8_t)~a, 8);        // Truncate back to 8 bits: 0011_0101.

    print_bits("a << 1 (times 2)", (uint8_t)(a << 1), 8); // The top bit falls off the byte.
    print_bits("a >> 4 (divide 16)", a >> 4, 8);      // 0xCA / 16 = 12 = 0xC.
    printf("6 & 1 = %d (bitwise)   6 && 1 = %d (logical)\n", 6 & 1, 6 && 1);
}

// -----------------------------------------------------------------------------
// STEP 3: Use Unsigned Types for Bit Work (and the Shift Traps)
// The C standard defines shifts precisely ONLY for unsigned values and for
// shift counts in the range 0 .. width-1. Everything else is a trap:
//   - Shifting by a count >= the width of the type (x << 32 on a 32-bit
//     value) or by a negative count is UNDEFINED BEHAVIOUR. x86 CPUs mask
//     the count to 5 bits, so x << 32 often "returns x", ARM returns 0, and
//     the optimiser may assume it never happens at all.
//   - Left-shifting a signed value so a 1 reaches or passes the sign bit is
//     UNDEFINED: `1 << 31` with a 32-bit int is UB, `1u << 31` is fine.
//   - Left-shifting a NEGATIVE signed value is UNDEFINED.
//   - Right-shifting a negative signed value is IMPLEMENTATION-DEFINED:
//     gcc and clang copy the sign bit in ("arithmetic shift"), but the
//     standard does not promise it.
// -----------------------------------------------------------------------------
#if 0   // Disabled on purpose: every line below is undefined behaviour.
    int  bad1 = 1 << 31;          // UB: result does not fit in a signed int.
    int  bad2 = -1 << 3;          // UB: left shift of a negative value.
    uint32_t x = 1;
    uint32_t bad3 = x << 32;      // UB: shift count equals the type width.
    uint32_t bad4 = x << -1;      // UB: negative shift count.
#endif

// FUNCTION: rotl32
// Purpose: Rotate a 32-bit value left by n (bits leaving the top re-enter at
//          the bottom), written so that NO input causes undefined behaviour.
// The count is reduced mod 32 with `& 31`, and (-n & 31) is the matching right
// shift; when n is 0 both shifts are 0 instead of the illegal 32. gcc and
// clang recognise this exact pattern and emit a single `rol` instruction.
static uint32_t rotl32(uint32_t x, unsigned n)
{
    n &= 31u;                                         // Keep the count in 0..31.
    return (x << n) | (x >> ((0u - n) & 31u));        // 0u - n wraps (unsigned), never UB.
}

static void step3_unsigned_and_shift_traps(void)
{
    printf("\n=== STEP 3: Unsigned Types and Shift Traps ===\n");
    uint32_t top = 1u << 31;                          // Unsigned: well defined.
    print_bits("1u << 31", top, 32);
    printf("UINT32_C(1) << 31 = %" PRIu32 " (UINT32_C gives the literal the right type)\n",
           UINT32_C(1) << 31);
    printf("1 << 31 on a signed int is UB, so this lesson never executes it.\n");

    // Implementation-defined (NOT undefined): shown because gcc and clang on
    // every mainstream CPU perform an arithmetic shift, which keeps the sign.
    int negative = -16;
    printf("-16 >> 2 = %d on gcc/clang (implementation-defined arithmetic shift)\n",
           negative >> 2);

    print_bits("0x80000001", 0x80000001u, 32);
    print_bits("rotl32(0x80000001, 4)", rotl32(0x80000001u, 4), 32); // Top bit wraps to bit 3.
    print_bits("rotl32(x, 0) is safe", rotl32(0x80000001u, 0), 32);  // No shift-by-32 UB.
}

// -----------------------------------------------------------------------------
// STEP 4: Masks - Set, Clear, Toggle and Test a Single Bit
// A MASK is a value whose 1-bits select the positions you want to touch.
// (1u << n) is the mask for bit n. The four fundamental operations:
//   set    : x | mask        (OR forces the bit to 1)
//   clear  : x & ~mask       (AND with the inverted mask forces it to 0)
//   toggle : x ^ mask        (XOR flips it)
//   test   : (x >> n) & 1    (or (x & mask) != 0)
// Industrial Note: Prefer static inline functions over macros such as
// #define SET_BIT(x, n) ((x) | (1u << (n))): functions type-check their
// arguments and evaluate each argument exactly once. The optimiser inlines
// them, so they cost nothing at -O2.
// -----------------------------------------------------------------------------
static inline uint32_t bit_set(uint32_t x, unsigned n)    { return x | (UINT32_C(1) << n); }
static inline uint32_t bit_clear(uint32_t x, unsigned n)  { return x & ~(UINT32_C(1) << n); }
static inline uint32_t bit_toggle(uint32_t x, unsigned n) { return x ^ (UINT32_C(1) << n); }
static inline bool     bit_test(uint32_t x, unsigned n)   { return (x >> n) & 1u; }

static void step4_single_bit_masks(void)
{
    printf("\n=== STEP 4: Set, Clear, Toggle, Test ===\n");
    uint32_t reg = 0x0Fu;                             // Pretend this is a hardware register.
    print_bits("start", reg, 8);
    reg = bit_set(reg, 6);                            // Turn bit 6 on.
    print_bits("set bit 6", reg, 8);
    reg = bit_clear(reg, 1);                          // Turn bit 1 off.
    print_bits("clear bit 1", reg, 8);
    reg = bit_toggle(reg, 0);                         // Flip bit 0 (1 -> 0).
    print_bits("toggle bit 0", reg, 8);
    reg = bit_toggle(reg, 0);                         // Flip it back (0 -> 1).
    print_bits("toggle bit 0 again", reg, 8);
    printf("test bit 6 -> %d, test bit 1 -> %d\n", bit_test(reg, 6), bit_test(reg, 1));
}

// -----------------------------------------------------------------------------
// STEP 5: Flags - Many Booleans Packed Into One Integer
// Give each option its own power of two, combine options with |, test with &.
// This is exactly how Unix file permissions (rwx = 4,2,1), open() flags
// (O_RDWR | O_CREAT) and countless APIs work: one int carries 32 yes/no
// answers, and passing it costs a single register.
// -----------------------------------------------------------------------------
enum Permission {
    PERM_EXEC  = 1 << 0,                              // 1 = 001
    PERM_WRITE = 1 << 1,                              // 2 = 010
    PERM_READ  = 1 << 2,                              // 4 = 100
};

// FUNCTION: perm_string
// Purpose: Render a 3-bit permission group as "rwx" style text into `out`.
static void perm_string(unsigned perms, char out[4])
{
    out[0] = (perms & PERM_READ)  ? 'r' : '-';        // Test each flag independently.
    out[1] = (perms & PERM_WRITE) ? 'w' : '-';
    out[2] = (perms & PERM_EXEC)  ? 'x' : '-';
    out[3] = '\0';                                    // Strings need a terminator.
}

static void step5_flags(void)
{
    printf("\n=== STEP 5: Flags Combined With | ===\n");
    unsigned perms = PERM_READ | PERM_WRITE;          // Combine: 100 | 010 = 110.
    char text[4];
    perm_string(perms, text);
    printf("READ|WRITE         = %u -> %s\n", perms, text);

    perms |= PERM_EXEC;                               // Add a flag.
    perm_string(perms, text);
    printf("after |= EXEC      = %u -> %s\n", perms, text);

    perms &= ~(unsigned)PERM_WRITE;                   // Remove a flag (cast: enum constants are int).
    perm_string(perms, text);
    printf("after &= ~WRITE    = %u -> %s\n", perms, text);

    // chmod 0755: an OCTAL literal (leading 0). Each octal digit is exactly
    // 3 bits, i.e. one rwx group: owner = 7, group = 5, others = 5.
    unsigned mode = 0755;
    char owner[4], group[4], other[4];
    perm_string((mode >> 6) & 07u, owner);            // Shift the group down, mask 3 bits.
    perm_string((mode >> 3) & 07u, group);
    perm_string(mode & 07u, other);
    printf("mode 0755          = %s%s%s (like `ls -l`)\n", owner, group, other);
}

// -----------------------------------------------------------------------------
// STEP 6: Packed Bit Fields - Extract and Insert With Shift + Mask
// To read a field of `len` bits starting at bit `pos`: shift it down to bit 0,
// then AND with a mask of `len` ones, which is (1 << len) - 1.
// To write a field: clear its old bits with an inverted, shifted mask, then
// OR in the new value shifted into place.
// Industrial Note: C struct bit-fields (lesson 10) look tidier, but their
// memory layout (bit order, padding) is implementation-defined. For anything
// that crosses a machine boundary (file formats, network packets, hardware
// registers) professionals use explicit shifts and masks like these.
// -----------------------------------------------------------------------------
static uint32_t field_mask(unsigned len)
{
    return (len >= 32u) ? UINT32_MAX : ((UINT32_C(1) << len) - 1u); // Avoid the shift-by-32 UB.
}

static uint32_t field_get(uint32_t x, unsigned pos, unsigned len)
{
    return (x >> pos) & field_mask(len);              // Move down, keep `len` bits.
}

static uint32_t field_set(uint32_t x, unsigned pos, unsigned len, uint32_t value)
{
    uint32_t mask = field_mask(len) << pos;           // Ones exactly where the field lives.
    return (x & ~mask) | ((value << pos) & mask);     // Clear the old bits, insert the new.
}

static void step6_bit_fields(void)
{
    printf("\n=== STEP 6: Packed Fields (RGB565 and FAT dates) ===\n");
    // RGB565: a 16-bit pixel used by many embedded displays.
    //   bits 15..11 = red (5 bits), 10..5 = green (6 bits), 4..0 = blue (5 bits)
    // Green gets the extra bit because human eyes are most sensitive to it.
    uint8_t r = 255, g = 128, b = 64;                 // An orange colour in 8-bit channels.
    uint16_t pixel = (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)); // Drop low bits.
    print_bits("RGB565 pixel", pixel, 16);
    unsigned r5 = field_get(pixel, 11, 5);            // Pull each channel back out.
    unsigned g6 = field_get(pixel, 5, 6);
    unsigned b5 = field_get(pixel, 0, 5);
    // Re-expand to 8 bits by replicating the top bits into the empty low bits,
    // so 5-bit 31 becomes 255 (not 248) and full brightness stays full.
    printf("decoded r=%u g=%u b=%u  -> 8-bit r=%u g=%u b=%u (precision was lost)\n",
           r5, g6, b5, (r5 << 3) | (r5 >> 2), (g6 << 2) | (g6 >> 4), (b5 << 3) | (b5 >> 2));

    // FAT file system date: year-1980 in bits 15..9, month in 8..5, day in 4..0.
    uint32_t date = 0;
    date = field_set(date, 9, 7, 2024 - 1980);        // 7 bits: years 1980..2107.
    date = field_set(date, 5, 4, 2);                  // 4 bits: month 1..12.
    date = field_set(date, 0, 5, 29);                 // 5 bits: day 1..31.
    print_bits("FAT date 2024-02-29", date, 16);
    printf("decoded: %" PRIu32 "-%02" PRIu32 "-%02" PRIu32 "\n",
           field_get(date, 9, 7) + 1980, field_get(date, 5, 4), field_get(date, 0, 5));
    date = field_set(date, 0, 5, 1);                  // Change only the day field.
    printf("after setting day=1: %" PRIu32 "-%02" PRIu32 "-%02" PRIu32 " (other fields untouched)\n",
           field_get(date, 9, 7) + 1980, field_get(date, 5, 4), field_get(date, 0, 5));
}

// -----------------------------------------------------------------------------
// STEP 7: Classic Bit Tricks
// x & (x - 1)     clears the LOWEST set bit. Subtracting 1 turns the lowest 1
//                 into 0 and every 0 below it into 1; AND-ing wipes them all.
// x & -x          isolates the lowest set bit. For unsigned x, -x is defined
//                 as 2^32 - x, which equals ~x + 1 (two's complement), so the
//                 only bit x and -x share is the lowest 1.
// x && !(x & (x-1)) is true exactly for powers of two (one bit set).
// (x + a - 1) & ~(a - 1) rounds x UP to a multiple of a (a = power of two);
//                 allocators use it to align addresses to 8 or 16 bytes.
// Industrial Note: __builtin_popcount and friends are GNU extensions (not
// allowed under -Wpedantic here); C23 adds the portable <stdbit.h>
// (stdc_count_ones). Compilers recognise the Kernighan loop below and emit
// the hardware POPCNT instruction when the target CPU supports it.
// -----------------------------------------------------------------------------
static unsigned popcount32(uint32_t x)
{
    unsigned count = 0;
    while (x != 0) {                                  // One iteration per SET bit, not per bit.
        x &= x - 1u;                                  // Kernighan: drop the lowest 1.
        count++;
    }
    return count;
}

static bool is_power_of_two(uint32_t x)
{
    return x != 0 && (x & (x - 1u)) == 0;             // 0 is excluded explicitly.
}

static uint32_t align_up(uint32_t x, uint32_t alignment) // alignment must be a power of two.
{
    return (x + alignment - 1u) & ~(alignment - 1u);  // Add "almost one step", drop the remainder.
}

static uint32_t next_power_of_two(uint32_t x)          // Smallest power of two >= x (x >= 1).
{
    x--;                                              // So exact powers map to themselves.
    x |= x >> 1;  x |= x >> 2;  x |= x >> 4;          // "Smear" the highest 1 into every
    x |= x >> 8;  x |= x >> 16;                       // lower position: 0001_0110 -> 0001_1111.
    return x + 1u;                                    // All ones + 1 = next power of two.
}

static void step7_classic_tricks(void)
{
    printf("\n=== STEP 7: Classic Bit Tricks ===\n");
    uint32_t x = 0x58u;                               // 0101_1000
    print_bits("x", x, 8);
    print_bits("x & (x - 1)", x & (x - 1u), 8);       // Lowest 1 (bit 3) removed.
    print_bits("x & -x", x & (0u - x), 8);            // Only bit 3 left. (0u - x) == -x, unsigned.
    printf("popcount(0x58) = %u, popcount(0xFFFFFFFF) = %u\n",
           popcount32(x), popcount32(UINT32_MAX));
    const uint32_t samples[] = {0, 1, 6, 64, 96, 1024};
    for (size_t i = 0; i < sizeof samples / sizeof samples[0]; i++) {
        printf("is_power_of_two(%4" PRIu32 ") = %-5s  next_power_of_two = %" PRIu32 "\n",
               samples[i], is_power_of_two(samples[i]) ? "true" : "false",
               samples[i] ? next_power_of_two(samples[i]) : 1u); // 0 has no "next": treat as 1.
    }
    printf("align_up(13, 8) = %" PRIu32 ", align_up(16, 8) = %" PRIu32 ", align_up(17, 16) = %" PRIu32 "\n",
           align_up(13, 8), align_up(16, 8), align_up(17, 16));
}

// -----------------------------------------------------------------------------
// STEP 8: XOR Tricks
// XOR has three magic properties: x ^ x = 0, x ^ 0 = x, and it is
// commutative/associative (order does not matter).
//   - XOR swap swaps two variables without a temporary. It is a PARTY TRICK:
//     if both pointers refer to the SAME object, the first XOR zeroes it and
//     the value is destroyed; and each step depends on the previous one, so
//     it is slower than a temp-variable swap, which the compiler turns into
//     free register renaming. Never use it in real code.
//   - The interview classic "every number appears twice except one; find it
//     in O(n) time and O(1) memory": XOR everything, the pairs cancel out.
// -----------------------------------------------------------------------------
static void xor_swap(unsigned *a, unsigned *b)
{
    if (a == b) {                                     // Guard against the aliasing disaster.
        return;
    }
    *a ^= *b;                                         // a = a^b
    *b ^= *a;                                         // b = b^(a^b) = a
    *a ^= *b;                                         // a = (a^b)^a = b
}

static void step8_xor_tricks(void)
{
    printf("\n=== STEP 8: XOR Tricks ===\n");
    unsigned a = 5, b = 10;
    xor_swap(&a, &b);
    printf("after xor_swap: a = %u, b = %u\n", a, b);

    const unsigned values[] = {4, 7, 9, 7, 4, 3, 9};  // 3 is the only unpaired value.
    unsigned acc = 0;
    for (size_t i = 0; i < sizeof values / sizeof values[0]; i++) {
        acc ^= values[i];                             // Pairs cancel: 7^7 = 0.
    }
    printf("the single unpaired number is %u\n", acc);
}

// -----------------------------------------------------------------------------
// STEP 9: Endianness and Portable Serialization
// A uint32_t occupies 4 bytes, but in which ORDER are they stored?
//   little-endian (x86, most ARM): lowest byte at the lowest address
//   big-endian (network byte order, many file formats): highest byte first
// Inspecting an object through an `unsigned char *` is always legal in C
// (character types may alias anything), so that is how we peek at the bytes.
// Industrial Note: never fwrite() or send() a raw integer to a file or
// socket: the reader may have the other byte order. Serialize explicitly with
// shifts as below; that code is correct on EVERY machine, no #ifdef needed.
// (POSIX offers htonl/ntohl in <arpa/inet.h> for the same job.)
// -----------------------------------------------------------------------------
static uint32_t bswap32(uint32_t x)
{
    return ((x & 0x000000FFu) << 24) |               // byte 0 -> byte 3
           ((x & 0x0000FF00u) << 8)  |               // byte 1 -> byte 2
           ((x & 0x00FF0000u) >> 8)  |               // byte 2 -> byte 1
           ((x & 0xFF000000u) >> 24);                // byte 3 -> byte 0
}

static void put_be32(uint8_t out[4], uint32_t x)
{
    out[0] = (uint8_t)(x >> 24);                      // Most significant byte first.
    out[1] = (uint8_t)(x >> 16);
    out[2] = (uint8_t)(x >> 8);
    out[3] = (uint8_t)x;                              // The cast keeps only the low 8 bits.
}

static uint32_t get_be32(const uint8_t in[4])
{
    // The (uint32_t) casts matter: in[0] is promoted to a SIGNED int, and
    // 0xFF << 24 does not fit in int, which would be undefined behaviour.
    return ((uint32_t)in[0] << 24) | ((uint32_t)in[1] << 16) |
           ((uint32_t)in[2] << 8)  |  (uint32_t)in[3];
}

static void step9_endianness(void)
{
    printf("\n=== STEP 9: Endianness and Serialization ===\n");
    uint32_t probe = 0x01020304u;
    const unsigned char *view = (const unsigned char *)&probe; // Legal byte-level view.
    printf("0x01020304 in memory: %02X %02X %02X %02X -> this machine is %s-endian\n",
           view[0], view[1], view[2], view[3], view[0] == 0x04 ? "little" : "big");
    printf("bswap32(0x01020304) = 0x%08" PRIX32 "\n", bswap32(probe));

    uint8_t wire[4];
    put_be32(wire, 0xDEADBEEFu);                      // Same bytes on every CPU.
    printf("big-endian bytes of 0xDEADBEEF: %02X %02X %02X %02X\n",
           wire[0], wire[1], wire[2], wire[3]);
    printf("decoded back: 0x%08" PRIX32 "\n", get_be32(wire));

    uint32_t copy;
    memcpy(&copy, wire, sizeof copy);                 // The WRONG way: raw reinterpretation.
    printf("raw memcpy of those bytes: 0x%08" PRIX32 " (byte order depends on the CPU!)\n", copy);
}

// -----------------------------------------------------------------------------
// STEP 10: Bitsets - One Bit per Element
// A bool array spends a whole byte (8 bits) per yes/no answer. A bitset
// spends one bit, so it is 8x smaller and more of it fits in the CPU cache.
// Element i lives in word i / 64 at bit i % 64. Because 64 is a power of two
// the compiler turns / and % into >> 6 and & 63.
// We use it for the Sieve of Eratosthenes: a set bit means "composite".
// -----------------------------------------------------------------------------
#define SIEVE_LIMIT 200u
#define BITSET_WORDS(n) (((n) + 63u) / 64u)           // Round up to whole 64-bit words.

typedef struct {
    uint64_t words[BITSET_WORDS(SIEVE_LIMIT)];        // 4 words = 256 bits >= 200.
} Bitset;

static void bitset_set(Bitset *s, unsigned i)  { s->words[i / 64u] |= UINT64_C(1) << (i % 64u); }
static bool bitset_test(const Bitset *s, unsigned i) { return (s->words[i / 64u] >> (i % 64u)) & 1u; }

static unsigned popcount64(uint64_t x)
{
    unsigned count = 0;
    for (; x != 0; x &= x - 1u) {                     // Kernighan again, on 64 bits.
        count++;
    }
    return count;
}

static void step10_bitset_sieve(void)
{
    printf("\n=== STEP 10: Bitset Sieve of Eratosthenes ===\n");
    Bitset composite = {{0}};                         // All bits 0: assume prime until proven otherwise.
    bitset_set(&composite, 0);                        // 0 and 1 are not prime by definition.
    bitset_set(&composite, 1);
    for (unsigned p = 2; p * p < SIEVE_LIMIT; p++) {
        if (!bitset_test(&composite, p)) {            // p is prime: cross out its multiples.
            for (unsigned m = p * p; m < SIEVE_LIMIT; m += p) { // Smaller multiples already done.
                bitset_set(&composite, m);
            }
        }
    }
    printf("primes below 100:");
    for (unsigned i = 0; i < 100; i++) {
        if (!bitset_test(&composite, i)) {
            printf(" %u", i);
        }
    }
    printf("\n");

    unsigned composite_count = 0;
    for (size_t w = 0; w < BITSET_WORDS(SIEVE_LIMIT); w++) {
        composite_count += popcount64(composite.words[w]); // Count 64 answers per step.
    }
    // Bits SIEVE_LIMIT..255 were never set, so they do not disturb the count.
    printf("primes below %u: %u\n", SIEVE_LIMIT, SIEVE_LIMIT - composite_count);
    printf("storage: bitset %zu bytes vs bool array %zu bytes\n",
           sizeof composite, (size_t)SIEVE_LIMIT * sizeof(bool));
}

int main(void)
{
    step1_binary_refresher();
    step2_operators();
    step3_unsigned_and_shift_traps();
    step4_single_bit_masks();
    step5_flags();
    step6_bit_fields();
    step7_classic_tricks();
    step8_xor_tricks();
    step9_endianness();
    step10_bitset_sieve();
    return EXIT_SUCCESS;
}

// -----------------------------------------------------------------------------
// TRY IT YOURSELF
// 1. Write `int highest_set_bit(uint32_t x)` (the index of the leftmost 1,
//    or -1 for 0) using only shifts and comparisons.
// 2. Add PERM_SETUID = 1 << 3 and extend perm_string to print 4 columns.
// 3. Extend Bitset with bitset_clear and bitset_toggle, then compute the
//    union (|) and intersection (&) of two bitsets word by word.
// 4. Compile with -fsanitize=undefined, move `1 << 31` out of the #if 0
//    block, and read the runtime report. Then put it back.
// 5. Serialize a uint16_t and a uint64_t in big-endian order; round-trip them.
// -----------------------------------------------------------------------------
