/* -----------------------------------------------------------------------------
 * 08_strings.c - Text Is Just Bytes With a Zero at the End
 *
 * Concept: C strings as '\0'-terminated char arrays, literals vs arrays,
 *          hand-written strlen/strcpy/strcmp, the <string.h> toolbox and its
 *          traps, safe formatting with snprintf, tokenizing, <ctype.h>,
 *          robust number parsing with strtol, and common string algorithms.
 * Use Case: Parsing config files, command-line arguments, network protocols
 *          (HTTP headers are text), log processing, and building messages.
 *          String bugs are among the most exploited in the history of C.
 *
 * Build & run:
 *   gcc -std=c17 -Wall -Wextra -Wpedantic -O2 -g src/08_strings.c -o 08_strings
 *   ./08_strings
 * -----------------------------------------------------------------------------
 */

#include <stdio.h>    // printf, puts, snprintf
#include <stdlib.h>   // EXIT_SUCCESS, strtol
#include <string.h>   // strlen, strcpy, strcmp, strchr, strstr, memmove, ...
#include <ctype.h>    // isalpha, isspace, toupper, ...
#include <errno.h>    // errno, ERANGE
#include <limits.h>   // INT_MIN, INT_MAX
#include <stdbool.h>  // bool, true, false (keywords only from C23 onwards)

#define ARRAY_LEN(a) (sizeof(a) / sizeof((a)[0]))

// Print the SIGN of a comparison (-1, 0, 1). The exact magnitude returned by
// strcmp is unspecified, and differs between libc versions and compile-time
// folding, so portable code only ever tests < 0, == 0 or > 0.
#define SIGN(x) (((x) > 0) - ((x) < 0))

// -----------------------------------------------------------------------------
// STEP 1: What a C String Really Is
// C has no string type. A "string" is a convention: a sequence of chars
// ending with the NUL character '\0' (byte value 0). Every string function
// walks memory until it finds that zero. Forget the terminator and the
// function keeps reading into neighbouring memory (UB, often a crash or a
// data leak).
//   "Hi" occupies 3 bytes: 'H' 'i' '\0'
// -----------------------------------------------------------------------------
static void step1_what_is_a_string(void)
{
    printf("\n=== STEP 1: What a C String Really Is ===\n");

    char word[] = "Hello";                   // Array sized by the compiler: 5 chars + '\0' = 6.
    printf("sizeof(word) = %zu (includes '\\0'), strlen(word) = %zu (excludes it)\n",
           sizeof(word), strlen(word));

    printf("bytes:");
    for (size_t i = 0; i < sizeof(word); i++) {
        printf(" %3d", word[i]);             // Show the numeric (ASCII) value of each byte.
    }
    printf("   <- the final 0 is the terminator\n");

    char manual[4] = {'C', 'a', 't', '\0'};  // Same as "Cat"; terminator written by hand.
    printf("manual: \"%s\"\n", manual);

    // Literal vs array, the #1 beginner confusion:
    char buf[] = "editable";                 // A private COPY of the literal, on the stack.
    const char *lit = "read-only";           // A POINTER into read-only memory (.rodata).
    buf[0] = 'E';                            // Fine: we own this array.
    printf("buf = \"%s\" (sizeof %zu = whole array), lit = \"%s\" (sizeof %zu = a pointer)\n",
           buf, sizeof(buf), lit, sizeof(lit));

#if 0
    char *p = "literal";  // Legal C (for historical reasons) but the bytes are
    p[0] = 'L';           // read-only: writing them is UB and on Linux crashes
                          // with SIGSEGV. Always declare such pointers const
                          // char * so the compiler rejects the write.
#endif
}

// -----------------------------------------------------------------------------
// FUNCTION: my_strlen
// Purpose: Count chars before the terminator. O(n): C strings do not store
// their length, so every strlen call rescans the whole string. Calling it in
// a loop condition (`for (i = 0; i < strlen(s); i++)`) makes the loop O(n^2).
// -----------------------------------------------------------------------------
static size_t my_strlen(const char *s)
{
    const char *p = s;                       // Second pointer that walks forward.
    while (*p != '\0') {
        p++;
    }
    return (size_t)(p - s);                  // Distance walked = number of chars.
}

// -----------------------------------------------------------------------------
// FUNCTION: my_strcpy
// Purpose: Copy src (including its '\0') into dst. Returns dst like strcpy.
// The CALLER must guarantee dst has at least strlen(src) + 1 bytes; the
// function cannot check because it only receives pointers. That is exactly
// why strcpy is dangerous.
// -----------------------------------------------------------------------------
static char *my_strcpy(char *dst, const char *src)
{
    size_t i = 0;
    do {
        dst[i] = src[i];                     // Copy first, test after: '\0' is copied too.
    } while (src[i++] != '\0');
    return dst;
}

// -----------------------------------------------------------------------------
// FUNCTION: my_strcmp
// Purpose: Lexicographic compare. Returns <0, 0 or >0. Compares as unsigned
// char (as the standard requires) so bytes >= 128 order correctly.
// -----------------------------------------------------------------------------
static int my_strcmp(const char *a, const char *b)
{
    while (*a != '\0' && *a == *b) {         // Advance while equal and not finished.
        a++;
        b++;
    }
    return (unsigned char)*a - (unsigned char)*b; // First difference decides.
}

// -----------------------------------------------------------------------------
// STEP 2: Writing the Basics Yourself
// Implementing these by hand is a top interview question and shows exactly
// what the library does under the hood.
// -----------------------------------------------------------------------------
static void step2_hand_written(void)
{
    printf("\n=== STEP 2: Writing the Basics Yourself ===\n");

    const char *msg = "pointer walk";
    printf("my_strlen(\"%s\") = %zu, strlen = %zu\n", msg, my_strlen(msg), strlen(msg));

    char copy[32];                           // 32 >= strlen(msg) + 1, so the copy is safe.
    my_strcpy(copy, msg);
    printf("my_strcpy -> \"%s\"\n", copy);

    printf("my_strcmp(\"apple\", \"apricot\") sign = %d, strcmp sign = %d\n",
           SIGN(my_strcmp("apple", "apricot")), SIGN(strcmp("apple", "apricot")));
    printf("my_strcmp(\"same\", \"same\") = %d\n", my_strcmp("same", "same"));
    printf("my_strcmp(\"Zoo\", \"apple\") sign = %d ('Z'=90 sorts before 'a'=97)\n",
           SIGN(my_strcmp("Zoo", "apple")));

    // NEVER compare strings with ==. That compares two ADDRESSES.
    char a[] = "same", b[] = "same";
    printf("a == b ? %s (different arrays); strcmp(a, b) == 0 ? %s\n",
           (void *)a == (void *)b ? "yes" : "no", strcmp(a, b) == 0 ? "yes" : "no");
}

// -----------------------------------------------------------------------------
// STEP 3: The <string.h> Toolbox (and Its Traps)
// Industrial Note: strcpy, strcat and sprintf trust that the destination is
// big enough. Many codebases ban them outright. Know your buffer sizes,
// check them, and prefer snprintf (STEP 4).
// -----------------------------------------------------------------------------
static void step3_string_h(void)
{
    printf("\n=== STEP 3: The <string.h> Toolbox (and Its Traps) ===\n");

    // strcpy / strcat with an explicit capacity check first.
    char path[32] = "/usr";
    const char *more = "/local/bin";
    if (strlen(path) + strlen(more) + 1 <= sizeof(path)) { // +1 for the terminator.
        strcat(path, more);                  // Appends at the existing '\0'.
    }
    printf("strcat with check: \"%s\"\n", path);

#if 0
    char small[4];
    strcpy(small, "overflow!");  // Writes 10 bytes into 4: stack buffer overflow.
                                 // gcc -O2 warns (-Wstringop-overflow); ASan reports it.
#endif

    // strncpy's trap: if src is too long it copies exactly n chars and does
    // NOT write a terminator. It also zero-pads when src is short. It was
    // designed for fixed-width fields in 1970s directory entries, not for
    // safe copying. Correct pattern: copy n-1 and terminate yourself.
    char field[6];
    strncpy(field, "truncate me", sizeof(field) - 1);  // Copies 5 chars, no '\0'.
    field[sizeof(field) - 1] = '\0';                    // Mandatory manual terminator.
    printf("strncpy + manual '\\0': \"%s\"\n", field);

    char padded[8];
    strncpy(padded, "ab", sizeof(padded));  // Short src: remaining bytes become '\0'.
    printf("strncpy zero-pads short input: byte[5] = %d\n", padded[5]);

    // Searching.
    const char *url = "https://example.com/docs/index.html";
    const char *colon = strchr(url, ':');    // FIRST occurrence of a char, or NULL.
    const char *slash = strrchr(url, '/');   // LAST occurrence of a char, or NULL.
    const char *host  = strstr(url, "example"); // First occurrence of a substring, or NULL.
    if (colon && slash && host) {            // Every search can fail: check for NULL.
        printf("scheme length = %td, file = \"%s\", host starts at offset %td\n",
               colon - url, slash + 1, host - url);
    }
    printf("strchr(url, '#') = %s\n", strchr(url, '#') ? "found" : "NULL (not found)");

    // Raw memory functions work on BYTES and ignore '\0'.
    char block[8];
    memset(block, '-', sizeof(block) - 1);   // Fill 7 bytes with '-'.
    block[7] = '\0';
    printf("memset: \"%s\"\n", block);

    // memcpy requires NON-overlapping buffers (its parameters are restrict).
    // memmove handles overlap correctly, e.g. shifting text inside one buffer.
    char text[16] = "abcdef";
    memmove(text + 2, text, strlen(text) + 1); // Shift right by 2, overlap is fine.
    text[0] = '>'; text[1] = '>';
    printf("memmove shift: \"%s\"\n", text);
}

// -----------------------------------------------------------------------------
// STEP 4: Safe Formatting with snprintf
// snprintf(buf, size, fmt, ...) never writes more than size bytes and always
// terminates (when size > 0). It RETURNS the length the full output WOULD
// have had. If that is >= size, the output was truncated. Checking the
// return value is what makes it safe.
// -----------------------------------------------------------------------------
static void step4_snprintf(void)
{
    printf("\n=== STEP 4: Safe Formatting with snprintf ===\n");

    char line[64];
    int n = snprintf(line, sizeof(line), "user=%s id=%d score=%.1f", "ada", 1815, 99.5);
    if (n >= 0 && (size_t)n < sizeof(line)) {  // Negative = encoding error.
        printf("fits: \"%s\" (%d chars)\n", line, n);
    }

    // The same 12-byte buffer, filled from data whose length varies.
    // (If you hard-code an obviously-too-long constant, gcc and clang warn
    // at compile time with -Wformat-truncation; real truncation comes from
    // runtime data, which is exactly why you must check the return value.)
    const char *cities[] = {"Oslo", "Rio de Janeiro"};
    for (size_t i = 0; i < ARRAY_LEN(cities); i++) {
        char tiny[12];
        n = snprintf(tiny, sizeof(tiny), "city=%s", cities[i]);
        if (n < 0) {
            puts("encoding error");
        } else if ((size_t)n >= sizeof(tiny)) {
            printf("TRUNCATED: \"%s\" (needed %d chars + 1 for '\\0', had %zu bytes)\n",
                   tiny, n, sizeof(tiny));
        } else {
            printf("fits:      \"%s\"\n", tiny);
        }
    }

    // Measuring first: snprintf(NULL, 0, ...) returns the needed length,
    // the standard trick to allocate an exactly-sized buffer (lesson 09).
    int needed = snprintf(NULL, 0, "%s-%04d", "build", 42);
    printf("snprintf(NULL, 0, ...) says we need %d chars\n", needed);
}

// -----------------------------------------------------------------------------
// STEP 5: Tokenizing and <ctype.h>
// strtok(str, delims) splits a string in place: it OVERWRITES each delimiter
// with '\0' and remembers its position in a hidden static variable. So the
// input must be writable (not a literal), it is destroyed, and strtok is not
// reentrant or thread-safe (you cannot tokenize two strings interleaved).
// POSIX strtok_r takes an explicit save pointer instead.
//
// <ctype.h> rule: the argument must be an unsigned char value or EOF.
// Passing a plain char that is negative (bytes >= 128 on x86 where char is
// signed) is UB, so always cast: isalpha((unsigned char)c).
// -----------------------------------------------------------------------------
static void step5_tokenize_and_ctype(void)
{
    printf("\n=== STEP 5: Tokenizing and <ctype.h> ===\n");

    char csv[] = "red,green,,blue";      // Writable copy, because strtok modifies it.
    int count = 0;
    for (char *tok = strtok(csv, ","); tok != NULL; tok = strtok(NULL, ",")) {
        printf("token %d: \"%s\"\n", ++count, tok); // NULL on later calls = "continue".
    }
    puts("note: strtok skipped the empty field between ,, (it merges delimiters)");

    const char *sample = "Hello, World 2024!";
    int letters = 0, digits = 0, spaces = 0, punct = 0;
    for (const char *p = sample; *p; p++) {
        unsigned char c = (unsigned char)*p;  // The mandatory cast.
        if (isalpha(c))      letters++;
        else if (isdigit(c)) digits++;
        else if (isspace(c)) spaces++;
        else if (ispunct(c)) punct++;
    }
    printf("\"%s\": letters=%d digits=%d spaces=%d punct=%d\n",
           sample, letters, digits, spaces, punct);

    char shout[] = "make me loud";
    for (char *p = shout; *p; p++) {
        *p = (char)toupper((unsigned char)*p); // toupper returns int; cast back to char.
    }
    printf("toupper: \"%s\"\n", shout);
}

// -----------------------------------------------------------------------------
// FUNCTION: parse_int
// Purpose: Convert text to int and REPORT failure. Returns true on success.
// atoi("abc") returns 0 and atoi("99999999999") is UB, with no way to tell
// either from a genuine "0". strtol reports everything:
//   - endptr shows where parsing stopped (== str means no digits at all)
//   - errno == ERANGE means the value overflowed long
// We additionally reject trailing junk and values outside int's range.
// -----------------------------------------------------------------------------
static bool parse_int(const char *str, int *out)
{
    char *end = NULL;
    errno = 0;                               // strtol only SETS errno on error; clear it first.
    long v = strtol(str, &end, 10);          // Base 10. Skips leading whitespace.
    if (end == str)                       return false; // No digits consumed.
    if (errno == ERANGE)                  return false; // Overflowed long.
    while (isspace((unsigned char)*end))  end++;        // Allow trailing whitespace.
    if (*end != '\0')                     return false; // Trailing garbage like "12abc".
    if (v < INT_MIN || v > INT_MAX)       return false; // Fits long but not int.
    *out = (int)v;
    return true;
}

// -----------------------------------------------------------------------------
// STEP 6: Parsing Numbers Robustly with strtol
// -----------------------------------------------------------------------------
static void step6_parse_numbers(void)
{
    printf("\n=== STEP 6: Parsing Numbers Robustly with strtol ===\n");

    const char *inputs[] = {"42", "  -17 ", "12abc", "abc", "", "99999999999999999999", "3000000000"};
    for (size_t i = 0; i < ARRAY_LEN(inputs); i++) {
        int value = 0;
        if (parse_int(inputs[i], &value)) {
            printf("\"%s\"%*s -> %d\n", inputs[i], (int)(24 - strlen(inputs[i])), "", value);
        } else {
            printf("\"%s\"%*s -> REJECTED\n", inputs[i], (int)(24 - strlen(inputs[i])), "");
        }
    }
}

// -----------------------------------------------------------------------------
// FUNCTION: reverse_in_place / count_words
// Purpose: Two classic exercises. reverse swaps from both ends inward.
// count_words counts transitions from "outside a word" to "inside a word",
// so multiple spaces, leading and trailing spaces are handled correctly.
// -----------------------------------------------------------------------------
static void reverse_in_place(char *s)
{
    size_t len = strlen(s);
    if (len < 2) return;                     // Nothing to do; also avoids len - 1 underflow.
    for (size_t i = 0, j = len - 1; i < j; i++, j--) {
        char t = s[i];
        s[i] = s[j];
        s[j] = t;
    }
}

static size_t count_words(const char *s)
{
    size_t words = 0;
    bool in_word = false;
    for (; *s; s++) {
        if (isspace((unsigned char)*s)) {
            in_word = false;                 // A space ends the current word.
        } else if (!in_word) {
            in_word = true;                  // Non-space after space: a new word begins.
            words++;
        }
    }
    return words;
}

// -----------------------------------------------------------------------------
// STEP 7: String Algorithms and Arrays of Strings
// `const char *names[]` is an array of POINTERS, each to a literal elsewhere
// in memory, so the strings can have different lengths. `char grid[3][8]`
// would instead be fixed 8-byte slots stored inline.
// -----------------------------------------------------------------------------
static void step7_algorithms(void)
{
    printf("\n=== STEP 7: String Algorithms and Arrays of Strings ===\n");

    char palindrome[] = "racecar", normal[] = "stressed";
    reverse_in_place(palindrome);
    reverse_in_place(normal);
    printf("reversed: \"%s\", \"%s\"\n", palindrome, normal);

    const char *sentence = "  the quick   brown fox  ";
    printf("count_words(\"%s\") = %zu\n", sentence, count_words(sentence));

    const char *names[] = {"Ada", "Grace", "Linus", "Ken"};
    printf("sizeof(names) = %zu (4 pointers x 8 bytes)\n", sizeof(names));
    size_t longest = 0;
    for (size_t i = 0; i < ARRAY_LEN(names); i++) {
        if (strlen(names[i]) > strlen(names[longest])) longest = i;
    }
    printf("longest name: %s (%zu chars)\n", names[longest], strlen(names[longest]));

    char fixed[3][8] = {"one", "two", "three"};  // 3 rows x 8 bytes, stored inline.
    printf("sizeof(fixed) = %zu, fixed[2] = \"%s\"\n", sizeof(fixed), fixed[2]);
}

int main(void)
{
    step1_what_is_a_string();
    step2_hand_written();
    step3_string_h();
    step4_snprintf();
    step5_tokenize_and_ctype();
    step6_parse_numbers();
    step7_algorithms();
    return EXIT_SUCCESS;
}

// -----------------------------------------------------------------------------
// TRY IT YOURSELF
// 1. Write `bool starts_with(const char *s, const char *prefix)` using strncmp.
// 2. Replace parse_int's base 10 with 0 and try "0x1F" and "017" (octal!).
// 3. Write a `trim()` that removes leading/trailing whitespace in place.
// 4. Enable the strcpy overflow in step3 and run under -fsanitize=address.
// 5. Why does `for (i = 0; i < strlen(s); i++)` get slow on a 1 MB string?
// -----------------------------------------------------------------------------
