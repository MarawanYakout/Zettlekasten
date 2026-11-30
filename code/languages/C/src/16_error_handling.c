/* -----------------------------------------------------------------------------
 * 16_error_handling.c - Failing Gracefully Without Exceptions
 *
 * Concept: C has no exceptions. Errors travel as return values (status
 *          codes, NULL, out-parameters), through errno, and through
 *          diagnostics on stderr. This lesson covers those conventions, the
 *          goto-cleanup pattern, assert vs runtime checks, variadic logging,
 *          checked arithmetic and other defensive habits.
 * Use Case: Every robust C program (servers, databases, firmware) is mostly
 *          error-handling code. Getting it right is what separates a demo
 *          from software that survives full disks, bad input and low memory.
 *
 * Build & run:
 *   gcc -std=c17 -Wall -Wextra -Wpedantic -O2 -g src/16_error_handling.c -o 16_errors
 *   ./16_errors                # error messages appear on stderr on purpose
 *   ./16_errors 2>/dev/null    # hide the diagnostics, keep the report
 * -----------------------------------------------------------------------------
 */

#include <stdio.h>    // printf, fprintf, vfprintf, perror, FILE, tmpfile
#include <stdlib.h>   // malloc, free, strtol, exit, EXIT_SUCCESS/FAILURE
#include <stdint.h>   // uint16_t, SIZE_MAX
#include <stdbool.h>  // bool
#include <string.h>   // strerror, strlen, memcpy
#include <limits.h>   // INT_MAX, INT_MIN
#include <errno.h>    // errno, EDOM, ERANGE, ENOENT
#include <stdarg.h>   // va_list, va_start, va_end: variable argument lists
#include <assert.h>   // assert (disabled when NDEBUG is defined)
#include <setjmp.h>   // setjmp, longjmp: non-local jumps (STEP 8)
#include <ctype.h>    // toupper

// -----------------------------------------------------------------------------
// FUNCTION: log_error  (plus the LOG_ERROR macro)
// Purpose: Print one diagnostic line to stderr with the function name and
//          line number, accepting printf-style arguments.
//
// VARIADIC FUNCTIONS: the `...` means "any number of extra arguments". Inside,
// a va_list walks them: va_start(args, last_named_param) begins, and
// vfprintf (the v = "takes a va_list" variant of fprintf) consumes them;
// va_end must always follow. Extra arguments undergo DEFAULT PROMOTIONS:
// char/short become int and float becomes double, which is why %f prints
// both float and double.
// Industrial Note: gcc/clang can type-check custom printf-like functions with
// __attribute__((format(printf, 3, 4))), a GNU extension we only mention
// here because this curriculum compiles with -Wpedantic.
// The macro supplies __func__ (C99: the current function's name) and
// __LINE__ automatically, so call sites stay short.
// -----------------------------------------------------------------------------
static unsigned g_errors_logged = 0;                  // Lets stdout report how many were logged.

static void log_error(const char *func, int line, const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);                              // Start after the last named parameter.
    fprintf(stderr, "[error] %s:%d: ", func, line);   // Diagnostics go to stderr (lesson 01).
    vfprintf(stderr, fmt, args);                      // Forward the caller's arguments.
    fputc('\n', stderr);
    va_end(args);                                     // Mandatory cleanup of the va_list.
    g_errors_logged++;
}
#define LOG_ERROR(...) log_error(__func__, __LINE__, __VA_ARGS__)

// -----------------------------------------------------------------------------
// STEP 1: Three Status-Code Conventions
// (a) 0 on success, -1 on failure, details in errno.  POSIX style: open(),
//     close(), read(). Our int_sqrt below follows it.
// (b) 0 on success, a NEGATIVE errno value on failure. Linux kernel style:
//     the error travels in the return value itself, no global state.
// (c) A project-specific enum plus a table of messages. Self-documenting,
//     and the compiler can warn when a switch forgets a case.
// Whatever you pick, pick ONE per project and apply it everywhere.
// -----------------------------------------------------------------------------
typedef enum {
    ERR_OK = 0,                                       // Zero = success, so `if (rc)` means "failed".
    ERR_INVALID_ARG,
    ERR_NO_MEMORY,
    ERR_PARSE,
    ERR_RANGE,
    ERR_IO,
    ERR_COUNT                                         // Not an error: the number of codes.
} ErrorCode;

static const char *const error_names[ERR_COUNT] = {   // Designated initializers keep the
    [ERR_OK]          = "ok",                         // table aligned with the enum even
    [ERR_INVALID_ARG] = "invalid argument",           // if someone reorders it.
    [ERR_NO_MEMORY]   = "out of memory",
    [ERR_PARSE]       = "parse error",
    [ERR_RANGE]       = "value out of range",
    [ERR_IO]          = "I/O error",
};
_Static_assert(sizeof error_names / sizeof error_names[0] == ERR_COUNT,
               "every ErrorCode needs a message");    // Fails the BUILD if they drift apart.

static const char *error_str(ErrorCode rc)
{
    return ((unsigned)rc < ERR_COUNT) ? error_names[rc] : "unknown error"; // Never index blindly.
}

// Convention (a): 0 / -1 + errno.
static int int_sqrt(int x, int *out)
{
    if (x < 0) {
        errno = EDOM;                                 // EDOM = "argument outside the domain".
        return -1;
    }
    int r = 0;
    while ((long long)(r + 1) * (r + 1) <= x) {       // long long: (r+1)^2 must not overflow int.
        r++;
    }
    *out = r;
    return 0;
}

// Convention (b): negative errno.
static int safe_divide(int a, int b, int *out)
{
    if (b == 0) {
        return -EDOM;                                 // Division by zero: undefined behaviour.
    }
    if (a == INT_MIN && b == -1) {
        return -ERANGE;                               // -INT_MIN does not fit in an int: also UB,
    }                                                 // and x86 actually traps (SIGFPE) on it.
    *out = a / b;
    return 0;
}

static void step1_status_codes(void)
{
    printf("\n=== STEP 1: Status-Code Conventions ===\n");
    int root = 0;
    if (int_sqrt(50, &root) == 0) {
        printf("(a) int_sqrt(50)  -> 0, result %d\n", root);
    }
    if (int_sqrt(-4, &root) == -1) {
        printf("(a) int_sqrt(-4)  -> -1, errno = EDOM: %s\n", strerror(errno));
    }
    const int cases[][2] = {{17, 5}, {1, 0}, {INT_MIN, -1}};
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        int q = 0;
        int rc = safe_divide(cases[i][0], cases[i][1], &q);
        if (rc == 0) {
            printf("(b) %d / %d -> %d\n", cases[i][0], cases[i][1], q);
        } else {
            printf("(b) %d / %d -> %d (%s)\n", cases[i][0], cases[i][1], rc, strerror(-rc));
        }
    }
    for (int code = ERR_OK; code <= ERR_COUNT; code++) {  // Includes one out-of-range value.
        printf("(c) code %d -> \"%s\"\n", code, error_str((ErrorCode)code));
    }
}

// -----------------------------------------------------------------------------
// STEP 2: Out-Parameters and NULL Returns
// A function has one return value. When it is spent on the status, the real
// result travels through an OUT-PARAMETER: a pointer the caller provides.
// Rule: on failure, leave the out-parameter untouched, so the caller's
// default value survives.
// Functions that return a POINTER usually signal failure with NULL
// (malloc, fopen, strchr). The caller MUST check before dereferencing.
// -----------------------------------------------------------------------------
static ErrorCode parse_port(const char *text, uint16_t *out)
{
    if (text == NULL || out == NULL) {
        return ERR_INVALID_ARG;                       // Validate at the API boundary.
    }
    char *end = NULL;
    errno = 0;                                        // strtol reports overflow ONLY via errno,
    long value = strtol(text, &end, 10);              // so it must be cleared first.
    if (end == text || *end != '\0') {
        return ERR_PARSE;                             // No digits at all, or trailing junk.
    }
    if (errno == ERANGE || value < 1 || value > 65535) {
        return ERR_RANGE;                             // Too big for long, or not a valid port.
    }
    *out = (uint16_t)value;                           // Written only on success.
    return ERR_OK;
}

static char *make_greeting(const char *name)
{
    if (name == NULL || name[0] == '\0') {
        return NULL;                                  // Invalid input: NULL, not a crash.
    }
    size_t size = strlen("Hello, !") + strlen(name) + 1;
    char *msg = malloc(size);
    if (msg == NULL) {
        return NULL;                                  // Out of memory: also NULL.
    }
    snprintf(msg, size, "Hello, %s!", name);          // Exactly sized: cannot truncate.
    return msg;                                       // Caller owns it and must free it.
}

static void step2_out_params_and_null(void)
{
    printf("\n=== STEP 2: Out-Parameters and NULL Returns ===\n");
    const char *const inputs[] = {"8080", "", "80x", "70000", "-1", "99999999999999999999"};
    for (size_t i = 0; i < sizeof inputs / sizeof inputs[0]; i++) {
        uint16_t port = 0;                            // Default survives a failed parse.
        // Print the input BEFORE the call: parse_port checks for text == NULL,
        // and after inlining gcc's -Wformat-overflow would otherwise imagine
        // a path where printf receives that NULL for %s.
        int width = printf("parse_port(\"%s\")", inputs[i]); // printf returns chars written,
        ErrorCode rc = parse_port(inputs[i], &port);
        printf("%*s -> %-18s port=%u\n", width < 36 ? 36 - width : 0, "", // which we use to
               error_str(rc), (unsigned)port);        // pad the next column into alignment.
        if (rc != ERR_OK) {
            LOG_ERROR("rejected port \"%s\": %s", inputs[i], error_str(rc));
        }
    }
    char *greeting = make_greeting("Ada");
    printf("make_greeting(\"Ada\") -> %s\n", greeting ? greeting : "(NULL)");
    free(greeting);
    char *none = make_greeting("");
    printf("make_greeting(\"\")    -> %s\n", none ? none : "(NULL)");
    free(none);                                       // free(NULL) is a harmless no-op.
}

// -----------------------------------------------------------------------------
// STEP 3: errno, perror and strerror
// errno is an int that library functions set to describe WHY they failed.
// The rules professionals follow:
//   1. Check errno ONLY after the function's return value says it failed.
//      Successful calls may leave garbage in errno (even change it).
//   2. For functions whose only failure signal is errno (strtol, strtod),
//      set errno = 0 right before the call.
//   3. Copy errno into a local variable immediately: the next library call,
//      even a printf, may overwrite it.
//   4. errno is thread-local: each thread has its own copy (see
//      lesson 19), so threads cannot clobber each other's errno.
// perror("context") prints "context: <message>" to stderr; strerror(code)
// returns the message text so you can format it yourself.
// -----------------------------------------------------------------------------
static void step3_errno(void)
{
    printf("\n=== STEP 3: errno, perror, strerror ===\n");
    const char *path = "/nonexistent-dir/lesson16.txt";
    FILE *f = fopen(path, "r");
    if (f == NULL) {                                  // Rule 1: the return value said "failed".
        int saved = errno;                            // Rule 3: save it before anything else.
        perror("fopen");                              // Goes to stderr.
        printf("fopen failed: errno %s ENOENT, message \"%s\"\n",
               saved == ENOENT ? "==" : "!=", strerror(saved));
    } else {
        fclose(f);                                    // Not expected, but never leak a FILE.
    }
    errno = 0;                                        // Rule 2.
    long big = strtol("123456789012345678901234567890", NULL, 10);
    int saved = errno;
    printf("strtol(huge) -> %s, clamped to LONG_MAX? %s\n",
           saved == ERANGE ? "ERANGE" : "no error", big == LONG_MAX ? "yes" : "no");
}

// -----------------------------------------------------------------------------
// STEP 4: Programmer Errors vs Runtime Errors
// RUNTIME errors come from the outside world: a missing file, bad user input,
// a full disk, no memory. They WILL happen, so handle and report them.
// PROGRAMMER errors are bugs: an index past the end, a NULL where the API
// contract forbids it, an "impossible" state. assert(condition) documents
// such contracts and aborts with file/line if one is violated.
// Industrial Note: compiling with -DNDEBUG (common in release builds)
// deletes every assert, so NEVER put side effects or real input validation
// inside one: `assert(fp = fopen(...))` would stop opening the file at all.
// _Static_assert (seen in STEP 1) checks at COMPILE time and costs nothing.
// -----------------------------------------------------------------------------
static int average_of_three(const int values[3])
{
    assert(values != NULL);                           // Contract: caller must pass an array.
    return (values[0] + values[1] + values[2]) / 3;
}

static void step4_assert(void)
{
    printf("\n=== STEP 4: assert for Bugs, Checks for Input ===\n");
#ifdef NDEBUG
    printf("NDEBUG is defined: assert() compiles to nothing in this build\n");
#else
    printf("NDEBUG is not defined: assert() checks are active\n");
#endif
    const int scores[3] = {70, 80, 90};
    printf("average_of_three -> %d (the assert passed silently)\n", average_of_three(scores));
#if 0
    average_of_three(NULL);   // Would print "Assertion `values != NULL' failed" and abort().
#endif
}

// -----------------------------------------------------------------------------
// STEP 5: Variadic Logging in Action
// log_error (top of file) takes any mix of arguments, like printf.
// -----------------------------------------------------------------------------
static void step5_logging(void)
{
    printf("\n=== STEP 5: Variadic Logging ===\n");
    unsigned before = g_errors_logged;
    LOG_ERROR("disk %s is %d%% full", "/dev/sda1", 97);    // Strings and ints.
    LOG_ERROR("temperature %.1f exceeds %c-limit", 81.5, 'T'); // double and char (promoted to int).
    LOG_ERROR("plain message, no extra arguments");
    printf("logged %u messages to stderr in this step (%u so far)\n",
           g_errors_logged - before, g_errors_logged);
}

// -----------------------------------------------------------------------------
// STEP 6: The goto-cleanup Pattern
// A function that acquires several resources (memory, files, locks) must
// release ALL of them on EVERY exit path. Repeating the release code before
// each `return` is how leaks are born. The idiom used throughout the Linux
// kernel, CPython and git:
//   - initialise every resource handle to NULL at the top,
//   - on any failure set the status and `goto cleanup`,
//   - one cleanup block at the bottom releases whatever is non-NULL.
// goto is safe here because it only ever jumps FORWARD to one exit label.
// We simulate a failure at each stage and count live resources to PROVE
// nothing leaks on any path (LeakSanitizer double-checks).
// -----------------------------------------------------------------------------
typedef enum { FAIL_NOWHERE, FAIL_ALLOC_INPUT, FAIL_ALLOC_OUTPUT, FAIL_OPEN_TEMP, FAIL_WRITE } FailPoint;
static const char *const fail_names[] = {"nowhere", "alloc input", "alloc output", "open temp", "write"};
static int g_live_resources = 0;                      // Acquired minus released.

static void *tracked_malloc(size_t size, bool simulate_failure)
{
    void *p = simulate_failure ? NULL : malloc(size);
    g_live_resources += (p != NULL);
    return p;
}

static void tracked_free(void *p)
{
    g_live_resources -= (p != NULL);
    free(p);
}

static ErrorCode export_report(FailPoint fail_at, long *bytes_out)
{
    ErrorCode rc = ERR_OK;
    char *input = NULL;                               // Every handle starts "not acquired".
    char *output = NULL;
    FILE *file = NULL;
    const size_t cap = 64;

    input = tracked_malloc(cap, fail_at == FAIL_ALLOC_INPUT);
    if (input == NULL) {
        rc = ERR_NO_MEMORY;
        LOG_ERROR("stage 1: cannot allocate input buffer");
        goto cleanup;
    }
    snprintf(input, cap, "%s", "sensor=42;status=ok");

    output = tracked_malloc(cap, fail_at == FAIL_ALLOC_OUTPUT);
    if (output == NULL) {
        rc = ERR_NO_MEMORY;
        LOG_ERROR("stage 2: cannot allocate output buffer");
        goto cleanup;                                 // input is still freed below.
    }
    for (size_t i = 0; i < cap; i++) {
        output[i] = (char)toupper((unsigned char)input[i]); // Copies the '\0' too.
        if (input[i] == '\0') {
            break;
        }
    }

    file = (fail_at == FAIL_OPEN_TEMP) ? NULL : tmpfile(); // Anonymous file, auto-deleted on close.
    if (file == NULL) {
        rc = ERR_IO;
        LOG_ERROR("stage 3: cannot open temporary file");
        goto cleanup;
    }
    g_live_resources++;
    if (fail_at == FAIL_WRITE || fputs(output, file) == EOF) {
        rc = ERR_IO;
        LOG_ERROR("stage 4: write failed");
        goto cleanup;
    }
    *bytes_out = ftell(file);                         // Position after writing = bytes written.

cleanup:                                              // Release in REVERSE order of acquisition.
    if (file != NULL) {
        g_live_resources--;
        if (fclose(file) != 0 && rc == ERR_OK) {      // fclose flushes: it CAN fail, so check it.
            rc = ERR_IO;
        }
    }
    tracked_free(output);                             // Safe even if still NULL.
    tracked_free(input);
    return rc;
}

static void step6_goto_cleanup(void)
{
    printf("\n=== STEP 6: goto-cleanup, Failure Injected at Every Stage ===\n");
    for (int f = FAIL_NOWHERE; f <= FAIL_WRITE; f++) {
        long bytes = -1;
        ErrorCode rc = export_report((FailPoint)f, &bytes);
        printf("fail at %-13s -> %-14s bytes=%-3ld live resources after return: %d\n",
               fail_names[f], error_str(rc), bytes, g_live_resources);
    }
}

// -----------------------------------------------------------------------------
// STEP 7: Defensive Programming
// - Validate arguments at API boundaries (public functions), document the
//   contract, and assert it inside private helpers.
// - Check integer arithmetic BEFORE it overflows: signed overflow is UB and
//   size calculations that wrap (count * size) are a classic source of heap
//   overflows (many real CVEs). C23 adds ckd_add/ckd_mul in <stdckdint.h>;
//   __builtin_add_overflow is the GNU equivalent. In C17 we write the
//   pre-checks by hand, as below.
// - Copy into buffers only after checking the size, and report truncation.
// - Never ignore a return value. If you deliberately discard one, cast it to
//   (void) so readers (and linters) see the decision was intentional. GNU's
//   __attribute__((warn_unused_result)) can enforce this at compile time.
// -----------------------------------------------------------------------------
static bool add_int_checked(int a, int b, int *out)
{
    if ((b > 0 && a > INT_MAX - b) || (b < 0 && a < INT_MIN - b)) {
        return false;                                 // Would overflow: refuse, do not compute.
    }
    *out = a + b;
    return true;
}

static bool mul_size_checked(size_t a, size_t b, size_t *out)
{
    if (a != 0 && b > SIZE_MAX / a) {                 // a * b > SIZE_MAX  <=>  b > SIZE_MAX / a
        return false;
    }
    *out = a * b;
    return true;
}

static ErrorCode copy_string(char *dst, size_t dst_size, const char *src)
{
    if (dst == NULL || src == NULL || dst_size == 0) {
        return ERR_INVALID_ARG;
    }
    size_t len = strlen(src);
    if (len >= dst_size) {                            // Need room for the '\0' as well.
        dst[0] = '\0';                                // Leave a valid (empty) string behind.
        return ERR_RANGE;
    }
    memcpy(dst, src, len + 1);
    return ERR_OK;
}

static void step7_defensive(void)
{
    printf("\n=== STEP 7: Defensive Programming ===\n");
    int sum = 0;
    printf("add_int_checked(2000000000, 200000000) -> %s (INT_MAX is %d)\n",
           add_int_checked(2000000000, 200000000, &sum) ? "ok" : "overflow refused", INT_MAX);
    if (add_int_checked(-5, 12, &sum)) {
        printf("add_int_checked(-5, 12) -> %d\n", sum);
    }
    size_t bytes = 0;
    printf("mul_size_checked(SIZE_MAX/2, 3) -> %s\n",
           mul_size_checked(SIZE_MAX / 2, 3, &bytes) ? "ok" : "overflow refused (no tiny malloc!)");
    if (mul_size_checked(1000, sizeof(double), &bytes)) {
        printf("mul_size_checked(1000, sizeof(double)) -> %zu bytes\n", bytes);
    }
    char small[8];
    printf("copy_string(\"short\")          -> %s\n", error_str(copy_string(small, sizeof small, "short")));
    printf("copy_string(\"far too long\")   -> %s, dst now \"%s\"\n",
           error_str(copy_string(small, sizeof small, "far too long")), small);
    printf("copy_string(NULL dst)          -> %s\n", error_str(copy_string(NULL, 8, "x")));
    int written = printf("printf returns the byte count (negative on failure): ");
    printf("%d\n", written);
    (void)fflush(stdout);                             // (void): result deliberately ignored.
}

// -----------------------------------------------------------------------------
// STEP 8: Fail-Fast, Graceful Degradation, and setjmp/longjmp
// FAIL-FAST: when continuing would corrupt data or the error cannot be
// handled sensibly (e.g. out of memory in a compiler), print a message and
// exit immediately. xmalloc below is the idiom from git and gcc.
// GRACEFUL DEGRADATION: when part of the job can still succeed (a server
// rejecting one bad request, a cache that falls back to disk), report the
// error and keep going. Libraries should almost never exit(): only the
// application knows which strategy fits.
// _Noreturn (C11) tells the compiler fatal() never returns, enabling better
// code and warnings. (C23 spells it [[noreturn]].)
//
// setjmp/longjmp is C's closest thing to throwing an exception: setjmp saves
// the CPU state, longjmp jumps back to it from deep inside nested calls. It
// is an exotic escape hatch: it skips every cleanup in between (leaks), local
// variables modified after setjmp need `volatile`, and jumping to a function
// that has already returned is UB. Prefer return codes; use it only for deep
// recursive parsers or interpreters, and keep it contained like below.
// -----------------------------------------------------------------------------
static _Noreturn void fatal(const char *message)
{
    fprintf(stderr, "fatal: %s\n", message);
    exit(EXIT_FAILURE);                               // exit() still flushes stdio buffers.
}

static void *xmalloc(size_t size)
{
    void *p = malloc(size);
    if (p == NULL && size != 0) {                     // malloc(0) may legally return NULL.
        fatal("out of memory");                       // No caller ever sees NULL.
    }
    return p;
}

static jmp_buf g_parse_recovery;                      // Where longjmp lands.

static int digit_or_jump(char c)
{
    if (c < '0' || c > '9') {
        longjmp(g_parse_recovery, 1);                 // "Throw": unwind straight to setjmp.
    }
    return c - '0';
}

static int sum_digits(const char *s)
{
    int total = 0;
    for (; *s != '\0'; s++) {
        total += digit_or_jump(*s);                   // May never return.
    }
    return total;
}

static bool try_sum_digits(const char *text, int *out)
{
    if (setjmp(g_parse_recovery) != 0) {              // Returns 0 now, 1 after a longjmp.
        return false;                                 // "Catch" block.
    }
    *out = sum_digits(text);
    return true;
}

static void step8_fail_fast_and_longjmp(void)
{
    printf("\n=== STEP 8: Fail-Fast and setjmp/longjmp ===\n");
    int *buffer = xmalloc(4 * sizeof *buffer);        // Either valid memory or the program exits.
    buffer[0] = 42;
    printf("xmalloc succeeded, buffer[0] = %d (fatal() was not needed)\n", buffer[0]);
    free(buffer);

    const char *const inputs[] = {"1234", "12x4"};
    for (size_t i = 0; i < sizeof inputs / sizeof inputs[0]; i++) {
        int total = 0;
        if (try_sum_digits(inputs[i], &total)) {
            printf("sum_digits(\"%s\") = %d\n", inputs[i], total);
        } else {
            printf("sum_digits(\"%s\") -> recovered via longjmp from a bad digit\n", inputs[i]);
        }
    }
}

int main(void)
{
    step1_status_codes();
    step2_out_params_and_null();
    step3_errno();
    step4_assert();
    step5_logging();
    step6_goto_cleanup();
    step7_defensive();
    step8_fail_fast_and_longjmp();
    printf("\nTotal LOG_ERROR diagnostics written to stderr: %u\n", g_errors_logged);
    return EXIT_SUCCESS;                              // Errors were HANDLED, so the run succeeded.
}

// -----------------------------------------------------------------------------
// TRY IT YOURSELF
// 1. Rebuild with -DNDEBUG and confirm STEP 4 reports that asserts are gone.
// 2. Remove the `goto cleanup` after the stage-2 failure and watch the
//    live-resource count (and -fsanitize=address) report the leak.
// 3. Make parse_port accept leading/trailing spaces but still reject "8 0".
// 4. Write `ErrorCode read_file(const char *path, char **out, size_t *len)`
//    that uses goto-cleanup and reports ERR_IO with errno details.
// 5. Run ./16_errors 2>/dev/null and ./16_errors >/dev/null to see the two
//    streams separated.
// -----------------------------------------------------------------------------
