/* -----------------------------------------------------------------------------
 * 11_file_io.c - Talking to Files: Streams, Text and Binary I/O
 *
 * Concept: The stdio stream abstraction (FILE *), opening modes, checking
 *          every I/O call with errno/perror/strerror, reading text safely
 *          line by line, binary records with fwrite/fread, random access with
 *          fseek/ftell, buffering, and creating temporary files securely.
 * Use Case: Configuration files, logs, CSV/JSON import, save games, database
 *          pages, any program whose data must outlive the process.
 *
 * Build & run:
 *   gcc -std=c17 -Wall -Wextra -Wpedantic -O2 -g src/11_file_io.c -o 11_file_io
 *   ./11_file_io
 * -----------------------------------------------------------------------------
 */

// -----------------------------------------------------------------------------
// FEATURE-TEST MACRO
// With -std=c17 glibc hides everything that is not ISO C. mkstemp, fdopen and
// fileno are POSIX functions, so we ask for POSIX.1-2008 explicitly. This
// define MUST come before the first #include to have any effect.
// -----------------------------------------------------------------------------
#define _POSIX_C_SOURCE 200809L

#include <stdio.h>    // FILE, fopen, fclose, fgets, fread, fwrite, fseek, ftell, perror
#include <stdlib.h>   // mkstemp (POSIX), EXIT_SUCCESS, EXIT_FAILURE
#include <string.h>   // strerror, strlen, strchr
#include <errno.h>    // errno, ENOENT, EEXIST
#include <unistd.h>   // close (POSIX), used if fdopen fails

// -----------------------------------------------------------------------------
// WHAT IS A STREAM?
// The kernel deals in *file descriptors*: small integers (0, 1, 2, 3...) that
// identify an open file, and raw read()/write() system calls. The C library
// wraps a descriptor in a `FILE` object that adds a memory BUFFER, so that a
// thousand tiny fputc calls become one big write() syscall. You never look
// inside a FILE; you only hold a `FILE *` handle and pass it to functions.
//
// fopen modes ("b" = binary; it is a no-op on Linux but matters on Windows,
// where text mode converts "\n" <-> "\r\n"):
//   "r"   read only; the file must exist
//   "w"   write only; create, or TRUNCATE an existing file to 0 bytes (!)
//   "a"   append; every write goes to the end, whatever fseek says
//   "r+"  read and write; file must exist; no truncation
//   "w+"  read and write; create or truncate
//   "a+"  read anywhere, writes always append
//   "wx"  (C11) like "w" but FAIL if the file already exists
// Industrial Note: "w" destroys data instantly. Many lost files were caused
// by opening the wrong path with "w". Use "wx" when you mean "create new".
// -----------------------------------------------------------------------------

#define SMALL_BUF 16          // Deliberately tiny to show long-line handling.

static void step1_standard_streams(void)
{
    printf("\n=== STEP 1: Standard Streams and File Descriptors ===\n");
    // stdin, stdout and stderr are FILE * values opened before main() runs.
    // fileno() (POSIX) reveals the kernel descriptor hidden inside each one.
    printf("stdin -> fd %d, stdout -> fd %d, stderr -> fd %d\n",
           fileno(stdin), fileno(stdout), fileno(stderr));
    fputs("fputs writes a string to ANY stream, without adding a newline\n", stdout);
}

static void step2_open_errors(const char *existing_path)
{
    printf("\n=== STEP 2: Every fopen Can Fail - errno, perror, strerror ===\n");

    // -------------------------------------------------------------------------
    // STEP 2: fopen returns NULL on failure and stores the reason in the
    // global `errno` (an int set by the library, defined in <errno.h>).
    //   perror("msg")      prints "msg: <reason>" to stderr
    //   strerror(errnum)   returns the reason as a string you can format
    // Industrial Note: read errno IMMEDIATELY after the failing call. Any
    // other library call (even printf) may overwrite it. errno is only
    // meaningful after a function has REPORTED failure; a successful call
    // may leave junk in it.
    // -------------------------------------------------------------------------
    FILE *f = fopen("/this/path/does/not/exist.txt", "r");
    if (f == NULL) {
        int saved = errno;                      // Save it before anything else runs.
        perror("fopen (diagnostic on stderr)"); // Goes to stderr.
        printf("fopen failed: errno == ENOENT? %s, message: \"%s\"\n",
               saved == ENOENT ? "yes" : "no", strerror(saved));
    } else {
        fclose(f);                              // Unexpected, but never leak a handle.
    }

    // C11 exclusive mode: refuse to clobber an existing file.
    f = fopen(existing_path, "wx");
    if (f == NULL) {
        int saved = errno;
        printf("fopen(existing, \"wx\") refused: errno == EEXIST? %s, message: \"%s\"\n",
               saved == EEXIST ? "yes" : "no", strerror(saved));
    } else {
        fclose(f);
    }
}

// -----------------------------------------------------------------------------
// FUNCTION: step3_write_text
// Purpose: Write three lines of text, one of them longer than SMALL_BUF.
// Returns 0 on success, -1 on any error (after reporting it).
// -----------------------------------------------------------------------------
static int step3_write_text(const char *path)
{
    printf("\n=== STEP 3: Writing Text - fprintf, fputs, fputc ===\n");
    FILE *f = fopen(path, "w");                 // Truncate: we own this temp file.
    if (f == NULL) {
        perror("fopen for writing");
        return -1;
    }
    fprintf(f, "line %d: hello file\n", 1);     // printf, but into a stream.
    fputs("line 2: this line is far longer than the tiny sixteen byte buffer\n", f);
    fputs("line 3: end", f);                    // Last line WITHOUT a trailing newline.
    fputc('\n', f);                             // One character; returns EOF on error.

    // fclose flushes the buffer to the kernel. That final write can FAIL
    // (disk full, network filesystem gone), and fclose is the only place you
    // learn about it. Ignoring its result means silently losing data.
    if (fclose(f) != 0) {
        perror("fclose");
        return -1;
    }
    puts("wrote 3 lines and closed the file (fclose result checked)");
    return 0;
}

static int step4_read_lines(const char *path)
{
    printf("\n=== STEP 4: Reading Lines with fgets (and Long Lines) ===\n");

    // -------------------------------------------------------------------------
    // STEP 4: fgets(buf, size, f) reads at most size-1 characters, stops
    // after a '\n' (which it KEEPS), and always '\0'-terminates. It returns
    // NULL at end-of-file or on error. If the buffer fills before a '\n'
    // arrives, you received only PART of a line: the rest comes next call.
    // Industrial Note: never use gets(); it has no size limit, caused the
    // 1988 Morris worm, and was removed from C11 entirely.
    // -------------------------------------------------------------------------
    FILE *f = fopen(path, "r");
    if (f == NULL) {
        perror("fopen for reading");
        return -1;
    }
    char buf[SMALL_BUF];
    int line_no = 1;
    int chunks = 0;
    while (fgets(buf, sizeof buf, f) != NULL) {     // The CORRECT loop condition.
        chunks++;
        char *newline = strchr(buf, '\n');          // Did we get the end of the line?
        if (newline != NULL) {
            *newline = '\0';                        // Strip it for printing.
            printf("  line %d ends with chunk \"%s\"\n", line_no, buf);
            line_no++;
        } else {
            printf("  line %d partial chunk  \"%s\"\n", line_no, buf);
        }
    }
    // fgets returned NULL: was it end-of-file or a real read error?
    if (ferror(f)) {
        perror("fgets");
        fclose(f);
        return -1;
    }
    printf("read %d lines in %d fgets calls (buffer was %d bytes)\n",
           line_no - 1, chunks, SMALL_BUF);
    fclose(f);                                      // Read-only: close result is not critical.
    return 0;
}

static int step5_count_chars(const char *path)
{
    printf("\n=== STEP 5: Character I/O - fgetc Returns int, and the feof Trap ===\n");

    // -------------------------------------------------------------------------
    // STEP 5: fgetc returns an `int`, not a `char`, because it must represent
    // all 256 byte values PLUS the special value EOF (usually -1). Storing it
    // in a `char` makes byte 0xFF indistinguishable from EOF (if char is
    // signed) or makes EOF never match (if char is unsigned): an infinite loop.
    // -------------------------------------------------------------------------
    FILE *f = fopen(path, "r");
    if (f == NULL) {
        perror("fopen");
        return -1;
    }
    int c;                                      // MUST be int.
    long total = 0, newlines = 0, digits = 0;
    while ((c = fgetc(f)) != EOF) {             // Read, then test the result.
        total++;
        if (c == '\n') newlines++;
        if (c >= '0' && c <= '9') digits++;
    }
    printf("characters=%ld newlines=%ld digits=%ld\n", total, newlines, digits);
    printf("after the loop: feof=%d ferror=%d (EOF reached, no error)\n",
           feof(f) != 0, ferror(f) != 0);
    fclose(f);

    // -------------------------------------------------------------------------
    // The `while (!feof(f))` ANTI-PATTERN (disabled; do not write this):
    // feof() only becomes true AFTER a read has already failed. The loop
    // below therefore runs one extra time: fgetc returns EOF, and that EOF
    // value is counted (or printed as a garbage character) as if it were
    // data. Always test the return value of the read itself, as above.
    // -------------------------------------------------------------------------
#if 0
    while (!feof(f)) {
        c = fgetc(f);           // On the last iteration c == EOF...
        total++;                // ...and is miscounted as a real character.
    }
#endif
    return 0;
}

static int step6_append(const char *path)
{
    printf("\n=== STEP 6: Append Mode ===\n");
    FILE *f = fopen(path, "a");                 // Existing content is preserved.
    if (f == NULL) {
        perror("fopen append");
        return -1;
    }
    fputs("line 4: appended later\n", f);       // Lands at the end of the file.
    if (fclose(f) != 0) {
        perror("fclose");
        return -1;
    }
    f = fopen(path, "r");
    if (f == NULL) {
        perror("fopen");
        return -1;
    }
    char line[128];                             // Big enough for every line here.
    int lines = 0;
    while (fgets(line, sizeof line, f) != NULL) {
        lines++;
    }
    printf("file now has %d lines; last line: %s", lines, line); // line keeps its '\n'.
    fclose(f);
    return 0;
}

static int step7_fscanf(void)
{
    printf("\n=== STEP 7: fscanf and Its Caveats ===\n");

    // -------------------------------------------------------------------------
    // STEP 7: tmpfile() creates an anonymous temporary file, opened "wb+",
    // that the OS deletes automatically when it is closed or the program
    // exits. Nothing to name, nothing to clean up, no race.
    // -------------------------------------------------------------------------
    FILE *f = tmpfile();
    if (f == NULL) {
        perror("tmpfile");
        return -1;
    }
    fputs("alice 90\nbob 85\ncarol oops\ndave 70\n", f);
    rewind(f);                                  // Back to byte 0 to read what we wrote.

    // fscanf returns the NUMBER OF ITEMS successfully converted, or EOF.
    // Caveats:
    //  - %s without a width (e.g. "%s") can overflow the buffer: always "%31s".
    //  - On a matching failure ("oops" is not an int) the bad input stays in
    //    the stream, so a naive loop spins forever on the same characters.
    //  - Overflowing numbers (e.g. 99999999999 into %d) are undefined behaviour.
    // Industrial Note: production code reads a line with fgets, then parses
    // it with strtol/sscanf, so one bad line can be reported and skipped.
    char name[32];
    int score;
    int items;
    while ((items = fscanf(f, "%31s %d", name, &score)) == 2) {
        printf("  parsed: %-6s %d\n", name, score);
    }
    printf("fscanf stopped with return value %d at the line \"%s oops\"\n", items, name);
    fclose(f);                                  // The anonymous file vanishes here.
    return 0;
}

// -----------------------------------------------------------------------------
// BINARY RECORDS
// fwrite/fread copy raw bytes between memory and a file: no formatting, no
// parsing, very fast. The file is an exact image of the struct in memory.
// -----------------------------------------------------------------------------
typedef struct Record {
    int    id;
    double balance;     // Note: 4 bytes of padding sit between id and balance.
} Record;

static int step8_binary_records(void)
{
    printf("\n=== STEP 8: Binary I/O with fwrite/fread, fseek/ftell ===\n");
    FILE *f = tmpfile();
    if (f == NULL) {
        perror("tmpfile");
        return -1;
    }
    const Record out[] = { { 1, 10.5 }, { 2, 250.0 }, { 3, -4.25 }, { 4, 99.99 } };
    const size_t n = sizeof out / sizeof out[0];

    // fwrite(ptr, item_size, item_count, stream) returns how many ITEMS were
    // fully written. Anything less than item_count is an error.
    size_t written = fwrite(out, sizeof out[0], n, f);
    if (written != n) {
        perror("fwrite");
        fclose(f);
        return -1;
    }

    // ftell reports the current byte offset; after writing, that is the size.
    long size = ftell(f);
    printf("wrote %zu records of %zu bytes -> file size %ld bytes\n", written, sizeof(Record), size);

    // Random access: jump straight to record #2 (0-based) without reading 0..1.
    // SEEK_SET = from start, SEEK_CUR = from current position, SEEK_END = from end.
    if (fseek(f, 2L * (long)sizeof(Record), SEEK_SET) != 0) {
        perror("fseek");
        fclose(f);
        return -1;
    }
    Record one;
    if (fread(&one, sizeof one, 1, f) == 1) {
        printf("record at index 2 -> id=%d balance=%.2f\n", one.id, one.balance);
    }

    rewind(f);                                  // Same as fseek(f, 0, SEEK_SET) + clear errors.
    Record in[8];                               // Room for MORE than we wrote.
    size_t got = fread(in, sizeof in[0], 8, f); // Asks for 8, receives 4: short read at EOF.
    printf("asked fread for 8 records, got %zu (feof=%d)\n", got, feof(f) != 0);
    double total = 0.0;
    for (size_t i = 0; i < got; i++) {
        total += in[i].balance;
    }
    printf("sum of balances read back = %.2f\n", total);
    fclose(f);

    // -------------------------------------------------------------------------
    // Industrial Note: dumping structs to disk is fine for a private cache,
    // but NOT for a file format shared between machines or program versions:
    //  - padding bytes differ between compilers (and may leak old memory),
    //  - byte order differs (x86 is little-endian, many network protocols and
    //    older CPUs are big-endian),
    //  - sizeof(long) is 8 on Linux but 4 on 64-bit Windows.
    // Real formats serialise field by field into fixed-width, fixed-endian
    // bytes (uint32_t written as 4 explicit bytes; see lesson 14).
    // -------------------------------------------------------------------------
    return 0;
}

static void step9_buffering(void)
{
    printf("\n=== STEP 9: Buffering, fflush, and Write Errors ===\n");

    // -------------------------------------------------------------------------
    // STEP 9: Writes sit in the FILE buffer until it fills, a newline arrives
    // (line-buffered terminals), fflush is called, or the file is closed.
    // A write error is therefore often reported LATE: fputs "succeeds" into
    // the buffer and the failure appears at fflush/fclose. Linux provides
    // /dev/full, a device that always fails with ENOSPC ("disk full"), which
    // makes this visible.
    // -------------------------------------------------------------------------
    FILE *f = fopen("/dev/full", "w");
    if (f == NULL) {
        puts("/dev/full not available on this system; skipping the demo");
        return;
    }
    int put_result = fputs("this data will never reach the disk\n", f);
    printf("fputs into the buffer returned %s\n", put_result >= 0 ? "success" : "EOF");
    int flush_result = fflush(f);               // NOW the kernel write happens, and fails.
    int saved = errno;
    printf("fflush returned %d -> \"%s\"\n", flush_result, strerror(saved));
    printf("ferror(f) = %d: the stream remembers the error\n", ferror(f) != 0);
    fclose(f);                                  // Result ignored: we already know it failed.
}

// -----------------------------------------------------------------------------
// FUNCTION: main
// Purpose: Creates one named temporary file securely, runs every step, and
// guarantees the file is removed on every exit path (goto-cleanup pattern,
// covered in depth in lesson 16).
//
// Why mkstemp and not tmpnam? tmpnam() only INVENTS a name. Between that
// moment and your fopen, an attacker can create a symlink with that name
// pointing at, say, your ~/.bashrc, and your program overwrites it: a
// "time-of-check to time-of-use" (TOCTOU) race. mkstemp() picks the name AND
// creates the file atomically with permissions 0600 (owner only), returning
// an already-open descriptor. gcc's linker even warns when you use tmpnam.
// -----------------------------------------------------------------------------
int main(void)
{
    int status = EXIT_FAILURE;                  // Pessimistic default; set to success at the end.
    char path[] = "/tmp/c_lesson11_XXXXXX";     // MUST be a writable array: mkstemp edits the Xs.

    int fd = mkstemp(path);                     // Atomically create a unique file.
    if (fd == -1) {
        perror("mkstemp");
        return EXIT_FAILURE;                    // Nothing created yet, nothing to clean.
    }
    FILE *f = fdopen(fd, "w");                  // Wrap the descriptor in a FILE stream.
    if (f == NULL) {
        perror("fdopen");
        close(fd);
        goto cleanup;                           // The file exists: we must still remove it.
    }
    fclose(f);                                  // Empty for now; closes fd as well.
    puts("created a private temp file with mkstemp (name not printed: it is random)");

    step1_standard_streams();
    step2_open_errors(path);
    if (step3_write_text(path) != 0)     goto cleanup;
    if (step4_read_lines(path) != 0)     goto cleanup;
    if (step5_count_chars(path) != 0)    goto cleanup;
    if (step6_append(path) != 0)         goto cleanup;
    if (step7_fscanf() != 0)             goto cleanup;
    if (step8_binary_records() != 0)     goto cleanup;
    step9_buffering();
    status = EXIT_SUCCESS;                      // Reached only if every step succeeded.

cleanup:
    if (remove(path) != 0) {                    // remove() deletes a file by name (ISO C).
        perror("remove");
        status = EXIT_FAILURE;
    } else {
        puts("\ntemp file removed; nothing left behind");
    }
    return status;
}

// -----------------------------------------------------------------------------
// TRY IT YOURSELF
// 1. Change SMALL_BUF to 128 and watch the partial chunks disappear.
// 2. Write a `copy_file(src, dst)` using fread/fwrite with a 4096-byte buffer
//    and check every return value, including fclose of the destination.
// 3. Run `strace -e trace=openat,write,close ./11_file_io` to see how few
//    write() syscalls the buffered stdio layer actually makes.
// 4. Serialise Record field by field (4-byte id, 8-byte double) so the file
//    contains no padding, and compare the file sizes.
// -----------------------------------------------------------------------------
