/* -----------------------------------------------------------------------------
 * 04_control_flow.c - Making Decisions and Repeating Work
 *
 * Concept: Branching (if / else, switch) and looping (while, do-while, for),
 *          break / continue, nested loops, goto for multi-level exits, loop
 *          counter types, infinite loops, and a menu-driven state machine.
 * Use Case: Every non-trivial program decides what to do next and repeats
 *          work: parsing input, retrying a network call, scanning an array,
 *          running a game loop or a server's event loop.
 *
 * Build & run:
 *   gcc -std=c17 -Wall -Wextra -Wpedantic -O2 -g src/04_control_flow.c -o 04_flow
 *   ./04_flow
 * -----------------------------------------------------------------------------
 */

#include <stdio.h>     // printf, putchar
#include <stdlib.h>    // EXIT_SUCCESS
#include <stdbool.h>   // bool, true, false
#include <stddef.h>    // size_t

// -----------------------------------------------------------------------------
// HOW THE CPU SEES CONTROL FLOW
// The CPU runs instructions one after another until it meets a JUMP. In the
// Assembly curriculum (lesson 04) you wrote `cmp` followed by `je`, `jl` or
// `jmp`. Every if, switch and loop in C compiles down to exactly those
// compare-and-jump instructions; C simply gives them readable structure.
// -----------------------------------------------------------------------------

// -----------------------------------------------------------------------------
// STEP 1: if / else if / else
// The conditions are tested top to bottom; the FIRST true one wins and the
// rest are skipped.
// -----------------------------------------------------------------------------
static void step1_if_else(void)
{
    printf("\n=== STEP 1: if / else if / else ===\n");

    const int scores[] = {95, 82, 71, 40};               // A fixed test data set.
    for (size_t i = 0; i < sizeof scores / sizeof scores[0]; i++) {
        int s = scores[i];
        char grade;
        if (s >= 90) {             // Checked first...
            grade = 'A';
        } else if (s >= 80) {      // ...only reached when s < 90.
            grade = 'B';
        } else if (s >= 70) {
            grade = 'C';
        } else {                   // The catch-all: everything else.
            grade = 'F';
        }
        printf("score %3d -> grade %c\n", s, grade);
    }
}

// -----------------------------------------------------------------------------
// STEP 2: Truthiness - What Counts as "True" in C?
// C17 has no special boolean in conditions: the rule is simply
//     0 (or 0.0, or a NULL pointer) is FALSE, EVERYTHING else is TRUE.
// -----------------------------------------------------------------------------
static void step2_truthiness(void)
{
    printf("\n=== STEP 2: Truthiness ===\n");

    const int values[] = {0, 1, -1, 42};
    for (size_t i = 0; i < 4; i++) {
        if (values[i]) {                                  // Same as values[i] != 0
            printf("%3d is TRUE\n", values[i]);
        } else {
            printf("%3d is FALSE\n", values[i]);
        }
    }
    const char *name = NULL;                              // A pointer to nothing.
    printf("NULL pointer in a condition is %s\n", name ? "TRUE" : "FALSE");
    // Industrial Note: Many style guides prefer explicit comparisons such as
    // `if (count != 0)` and `if (ptr != NULL)` for numbers and pointers, and
    // reserve bare `if (flag)` for real booleans. The intent is clearer.
}

// -----------------------------------------------------------------------------
// STEP 3: Braces, Dangling else, and the = vs == Bug
// -----------------------------------------------------------------------------
static void step3_braces_and_equality(void)
{
    printf("\n=== STEP 3: Braces and the = vs == Bug ===\n");

    // DANGLING ELSE: without braces, an `else` belongs to the NEAREST `if`,
    // no matter how you indent it. This code reads like "if a is false,
    // print 'a is false'" but actually means "if a and not b":
#if 0
    if (a)
        if (b)
            puts("a and b");
    else                         // Belongs to `if (b)`, NOT to `if (a)`!
        puts("a is false");
#endif
    // Industrial Note: Always use braces, even for one-line bodies. Apple's
    // 2014 "goto fail" TLS bug was a duplicated unbraced line that skipped
    // certificate verification for millions of devices.

    // = is ASSIGNMENT, == is COMPARISON. `if (x = 5)` stores 5 into x and
    // then tests 5, which is always true. gcc's -Wparentheses (in -Wall)
    // warns: "suggest parentheses around assignment used as truth value".
    int x = 3;
#if 0
    if (x = 5) { }               // BUG: always true, and x is now 5
#endif
    if (x == 5) {                // Correct comparison.
        printf("x is five\n");
    } else {
        printf("x == 5 is false, x is still %d\n", x);
    }
    // When assignment inside a condition IS intended, double parentheses plus
    // an explicit comparison document it, e.g. while ((c = getchar()) != EOF).
}

// -----------------------------------------------------------------------------
// STEP 4: switch
// switch jumps directly to the matching `case`. The compiler often builds a
// JUMP TABLE (an array of addresses), making it O(1) instead of a chain of
// comparisons. Rules: the controlling value must be an integer type (int,
// char, enum: not a string or a double) and case labels must be constants.
// -----------------------------------------------------------------------------
static void step4_switch(void)
{
    printf("\n=== STEP 4: switch ===\n");

    // Stacked labels: several cases sharing one body. No statements between
    // them, so this is not an accidental fallthrough.
    const char *word = "Education";
    int vowels = 0, others = 0;
    for (size_t i = 0; word[i] != '\0'; i++) {           // Walk until the string end.
        switch (word[i]) {
        case 'a': case 'e': case 'i': case 'o': case 'u':
        case 'A': case 'E': case 'I': case 'O': case 'U':
            vowels++;
            break;                     // break leaves the switch, not the loop.
        default:                       // Any value not listed above.
            others++;
            break;                     // Optional on the last label, but good hygiene.
        }
    }
    printf("\"%s\": %d vowels, %d other letters\n", word, vowels, others);

    // Deliberate FALLTHROUGH: without `break`, execution continues into the
    // next case's code. Here higher roles accumulate the lower roles' rights.
    // gcc's -Wimplicit-fallthrough (in -Wextra) warns about a missing break
    // UNLESS a comment such as "fall through" marks it as intentional.
    // (C23 adds the [[fallthrough]]; attribute for the same purpose.)
    const int roles[] = {3, 2, 1};     // 3 = admin, 2 = editor, 1 = viewer
    for (size_t r = 0; r < 3; r++) {
        printf("role %d can:", roles[r]);
        switch (roles[r]) {
        case 3:
            printf(" delete");
            // fall through
        case 2:
            printf(" write");
            // fall through
        case 1:
            printf(" read");
            break;
        default:
            printf(" nothing");
            break;
        }
        printf("\n");
    }
}

// -----------------------------------------------------------------------------
// STEP 5: while and do-while
// while      : test FIRST, body may run zero times.
// do-while   : body FIRST, test after, so it always runs at least once.
// -----------------------------------------------------------------------------
static void step5_while_loops(void)
{
    printf("\n=== STEP 5: while and do-while ===\n");

    int n = 4096, digit_sum = 0;
    while (n > 0) {                    // Repeat while there are digits left.
        digit_sum += n % 10;           // Take the last decimal digit...
        n /= 10;                       // ...and drop it.
    }
    printf("digit sum of 4096 = %d\n", digit_sum);

    // Counting digits shows why do-while exists: the number 0 has ONE digit,
    // but a while loop would never enter its body for 0.
    int value = 0, digits_while = 0, digits_do = 0;
    int t = value;
    while (t != 0) { digits_while++; t /= 10; }          // Body skipped: reports 0.
    t = value;
    do { digits_do++; t /= 10; } while (t != 0);         // Runs once: reports 1.
    printf("digits in 0: while-loop says %d, do-while says %d (correct)\n",
           digits_while, digits_do);
}

// -----------------------------------------------------------------------------
// STEP 6: for, break and continue
// for (init; condition; step) { body } is a while loop with its three
// bookkeeping parts gathered on one line.
// -----------------------------------------------------------------------------
static void step6_for_break_continue(void)
{
    printf("\n=== STEP 6: for, break and continue ===\n");

    int sum = 0;
    for (int i = 1; i <= 100; i++) {   // i exists only inside this loop (C99+).
        sum += i;
    }
    printf("1 + 2 + ... + 100 = %d (Gauss: 100*101/2 = %d)\n", sum, 100 * 101 / 2);

    const int data[] = {4, 7, 10, -3, 8};
    int even_sum = 0;
    for (size_t i = 0; i < 5; i++) {
        if (data[i] < 0) {
            printf("negative value %d at index %zu: break\n", data[i], i);
            break;                     // Leave the loop immediately.
        }
        if (data[i] % 2 != 0) {
            continue;                  // Skip the rest of THIS iteration only.
        }
        even_sum += data[i];
    }
    printf("sum of even values before the negative one = %d\n", even_sum);

    for (int i = 0, j = 10; i < j; i += 3, j -= 3) {     // Two counters via the comma operator.
        printf("i = %d, j = %d\n", i, j);
    }
}

// -----------------------------------------------------------------------------
// STEP 7: Nested Loops and Leaving Them Early
// `break` only exits the INNERMOST loop. To leave several levels at once,
// use a flag or a goto (one of the few accepted uses of goto in C).
// -----------------------------------------------------------------------------
static void step7_nested_loops(void)
{
    printf("\n=== STEP 7: Nested Loops ===\n");

    const int grid[3][4] = {{1, 2, 3, 4}, {5, 6, 7, 8}, {9, 10, 11, 12}};
    const int target = 7;

    // Option A: a flag checked by the outer loop condition.
    bool found = false;
    int row = -1, col = -1;
    for (int r = 0; r < 3 && !found; r++) {
        for (int c = 0; c < 4; c++) {
            if (grid[r][c] == target) {
                found = true; row = r; col = c;
                break;                 // Leaves the inner loop; the flag stops the outer.
            }
        }
    }
    printf("flag search: %d found at row %d, col %d\n", target, row, col);

    // Option B: goto jumps forward to a label, leaving both loops at once.
    for (int r = 0; r < 3; r++) {
        for (int c = 0; c < 4; c++) {
            if (grid[r][c] == target) {
                printf("goto search: %d found at row %d, col %d\n", target, r, c);
                goto search_done;
            }
        }
    }
    printf("not found\n");             // Skipped when the goto fires.
search_done:
    // Industrial Note: goto is fine for jumping FORWARD out of nested loops
    // or to a shared cleanup block (lesson 16). Jumping backwards to build
    // loops creates "spaghetti code"; use real loops for that.
    printf("search finished\n");
}

// -----------------------------------------------------------------------------
// STEP 8: Loop Counter Types and Off-by-One Errors
// -----------------------------------------------------------------------------
static void step8_counter_pitfalls(void)
{
    printf("\n=== STEP 8: Loop Counter Pitfalls ===\n");

    const char letters[] = {'a', 'b', 'c', 'd'};
    size_t n = sizeof letters;                           // 4 elements, valid indexes 0..3

    // PITFALL: counting DOWN with an unsigned size_t. `i >= 0` is always
    // true for an unsigned value, so after i == 0 the decrement wraps to
    // SIZE_MAX and the loop reads far outside the array. gcc -Wextra
    // (-Wtype-limits) warns that the comparison is always true.
#if 0
    for (size_t i = n - 1; i >= 0; i--) { putchar(letters[i]); }  // Never ends
#endif
    // Correct idiom: test-and-decrement in the condition ("i goes to zero").
    printf("reversed: ");
    for (size_t i = n; i-- > 0; ) {    // Checks i > 0, THEN decrements, so body sees n-1..0.
        putchar(letters[i]);
    }
    putchar('\n');

    // PITFALL: `i <= n` touches index n, one past the end (out of bounds).
    // Canonical forward loop: start at 0, stop BEFORE the length: i < n.
    printf("forward : ");
    for (size_t i = 0; i < n; i++) {
        putchar(letters[i]);
    }
    putchar('\n');

    // PITFALL: floating-point loop counters. 0.1 is not exact, so
    // for (double x = 0; x != 1.0; x += 0.1) never hits 1.0 exactly and runs
    // forever. Loop over integers and compute the double from them.
    int steps = 0;
    for (int k = 0; k <= 10; k++) {
        double x = k / 10.0;           // 0.0, 0.1, ... 1.0 computed fresh each time
        (void)x;                       // Cast to void: "intentionally unused here".
        steps++;
    }
    printf("integer-driven float loop ran %d times as expected\n", steps);
}

// -----------------------------------------------------------------------------
// STEP 9: Worked Examples
// -----------------------------------------------------------------------------
static void step9_examples(void)
{
    printf("\n=== STEP 9: Worked Examples ===\n");

    // FizzBuzz: the most famous screening exercise. Test 15 FIRST, otherwise
    // the 3 or 5 branch would capture multiples of 15.
    printf("FizzBuzz:");
    for (int i = 1; i <= 15; i++) {
        if (i % 15 == 0)      printf(" FizzBuzz");
        else if (i % 3 == 0)  printf(" Fizz");
        else if (i % 5 == 0)  printf(" Buzz");
        else                  printf(" %d", i);
    }
    printf("\n");

    // Sieve of Eratosthenes: cross out multiples of each prime. Starting at
    // p*p is valid because smaller multiples were crossed out by smaller primes.
    enum { LIMIT = 50 };               // A compile-time constant usable as an array size.
    bool composite[LIMIT + 1] = {false};  // All "maybe prime" to start.
    for (int p = 2; p * p <= LIMIT; p++) {
        if (!composite[p]) {
            for (int m = p * p; m <= LIMIT; m += p) {
                composite[m] = true;
            }
        }
    }
    printf("primes <= %d:", LIMIT);
    for (int i = 2; i <= LIMIT; i++) {
        if (!composite[i]) printf(" %d", i);
    }
    printf("\n");

    // Euclid's GCD (about 300 BC): gcd(a, b) == gcd(b, a mod b).
    int a = 1071, b = 462;
    while (b != 0) {
        int rem = a % b;
        a = b;
        b = rem;
    }
    printf("gcd(1071, 462) = %d\n", a);

    // Collatz: halve even numbers, map odd n to 3n + 1, until reaching 1.
    // Nobody has proven this always terminates (an open problem since 1937).
    long long c = 27;
    int collatz_steps = 0;
    long long peak = c;
    while (c != 1) {
        c = (c % 2 == 0) ? c / 2 : 3 * c + 1;
        if (c > peak) peak = c;
        collatz_steps++;
    }
    printf("Collatz(27) reaches 1 after %d steps, peaking at %lld\n", collatz_steps, peak);
}

// -----------------------------------------------------------------------------
// STEP 10: Infinite Loop + switch = A Menu-Driven State Machine
// Real programs (shells, servers, games, firmware) run `for (;;)` until told
// to stop. Here the "user input" is a fixed script, so the run is
// deterministic. The machine is an ATM with two STATES, and each command
// is only legal in certain states.
// -----------------------------------------------------------------------------
static void step10_state_machine(void)
{
    printf("\n=== STEP 10: Menu-Driven State Machine ===\n");

    enum atm_state { CARD_OUT, CARD_IN };                // Named integer constants (lesson 10).
    const char commands[] = {'D', 'I', 'D', 'W', 'W', 'B', 'E', 'Q', 'D'};
    const int  amounts[]  = { 10,   0, 100,  30, 500,   0,   0,   0,  99};

    enum atm_state state = CARD_OUT;
    int balance = 0;
    size_t pc = 0;                     // "Program counter" into the command script.

    for (;;) {                         // Infinite loop: the exit is inside.
        char cmd = commands[pc];
        int amt = amounts[pc];
        pc++;
        if (cmd == 'Q') {
            printf("[Q] quit: leaving the loop (remaining commands ignored)\n");
            break;
        }
        switch (state) {               // Outer switch: which state are we in?
        case CARD_OUT:
            if (cmd == 'I') {
                state = CARD_IN;
                printf("[I] card inserted\n");
            } else {
                printf("[%c] rejected: insert a card first\n", cmd);
            }
            break;
        case CARD_IN:
            switch (cmd) {             // Inner switch: which command?
            case 'D': balance += amt; printf("[D] deposit %d -> balance %d\n", amt, balance); break;
            case 'W':
                if (amt <= balance) {
                    balance -= amt;
                    printf("[W] withdraw %d -> balance %d\n", amt, balance);
                } else {
                    printf("[W] withdraw %d refused: insufficient funds\n", amt);
                }
                break;
            case 'B': printf("[B] balance is %d\n", balance); break;
            case 'E': state = CARD_OUT; printf("[E] card ejected\n"); break;
            default:  printf("[%c] unknown command\n", cmd); break;
            }
            break;
        }
        if (pc >= sizeof commands) {   // Defensive: never run past the script.
            break;
        }
    }
    // Industrial Note: Modelling behaviour as explicit states and transitions
    // makes illegal sequences (withdraw without a card) impossible by design.
    // Protocol parsers (HTTP, TCP) and embedded controllers are built this way.
}

// -----------------------------------------------------------------------------
// FUNCTION: main
// Purpose: Run every step in order.
// -----------------------------------------------------------------------------
int main(void)
{
    step1_if_else();
    step2_truthiness();
    step3_braces_and_equality();
    step4_switch();
    step5_while_loops();
    step6_for_break_continue();
    step7_nested_loops();
    step8_counter_pitfalls();
    step9_examples();
    step10_state_machine();
    return EXIT_SUCCESS;
}

// -----------------------------------------------------------------------------
// TRY IT YOURSELF
// 1. Remove the "fall through" comments in STEP 4 and rebuild with -Wextra.
// 2. Rewrite the sieve with LIMIT = 1000000 and time it. Then make it skip
//    even numbers entirely and measure again.
// 3. Find the starting value below 10000 with the longest Collatz chain.
// 4. Add a 'T' (transfer) command to the ATM that is only legal in CARD_IN.
// -----------------------------------------------------------------------------
