/* -----------------------------------------------------------------------------
 * 15_data_structures.c - Building the Classic Containers by Hand
 *
 * Concept: Singly linked lists (and the pointer-to-pointer trick), a stack on
 *          a growable array, a queue as a ring buffer, and a hash table with
 *          separate chaining. Each comes with its Big-O costs and the
 *          real-world reasons to pick one over another.
 * Use Case: C has no built-in containers. Every C codebase (the Linux kernel,
 *          Redis, SQLite, game engines) carries its own versions of exactly
 *          these four structures, and interviewers love asking you to write
 *          them on a whiteboard.
 *
 * Build & run:
 *   gcc -std=c17 -Wall -Wextra -Wpedantic -O2 -g src/15_data_structures.c -o 15_ds
 *   ./15_ds
 * -----------------------------------------------------------------------------
 */

#include <stdio.h>    // printf, puts
#include <stdlib.h>   // malloc, realloc, free, EXIT_SUCCESS
#include <stdint.h>   // uint64_t, UINT64_C
#include <stdbool.h>  // bool
#include <string.h>   // strlen, memcpy, strcmp

// -----------------------------------------------------------------------------
// STEP 1: Singly Linked List
// Each NODE is a separate heap allocation holding a value and a pointer to
// the next node; the last node points to NULL. The list itself is just a
// pointer to the first node (the "head").
//
//   head -> [ 3 | * ] -> [ 1 | * ] -> [ 4 | NULL ]
//
// Big-O: push_front O(1), push_back O(n) (O(1) if you also keep a tail
// pointer), find O(n), remove O(n) to find + O(1) to unlink, index O(n).
// Industrial Note: lists insert/remove in the middle cheaply, but every node
// lives at a random heap address, so walking a list is a chain of cache
// misses. For most workloads a plain dynamic array is several times faster
// even for operations that are "O(n)" on the array. Use lists when you need
// stable node addresses or O(1) splicing (e.g. the Linux kernel's list_head).
// -----------------------------------------------------------------------------
typedef struct Node {
    int value;                                        // The payload.
    struct Node *next;                                // `struct Node` because the typedef
} Node;                                               // name does not exist yet on this line.

// FUNCTION: node_new
// Purpose: Allocate and initialise one node; returns NULL if memory runs out.
static Node *node_new(int value)
{
    Node *n = malloc(sizeof *n);                      // sizeof *n stays correct if the type changes.
    if (n == NULL) {
        return NULL;                                  // Let the caller decide how to react.
    }
    n->value = value;
    n->next = NULL;
    return n;
}

// FUNCTION: list_push_front
// Purpose: O(1) insert at the head. Takes Node ** because it must CHANGE the
//          caller's head pointer (C passes by value; lesson 07).
static bool list_push_front(Node **head, int value)
{
    Node *n = node_new(value);
    if (n == NULL) {
        return false;
    }
    n->next = *head;                                  // New node points at the old first node.
    *head = n;                                        // The caller's head now points at it.
    return true;
}

// FUNCTION: list_push_back
// Purpose: O(n) append. `link` always points at the pointer we may overwrite:
//          first the head itself, then some node's `next` field. Because we
//          hold the address of "the pointer to fix", the empty list needs
//          no special case.
static bool list_push_back(Node **head, int value)
{
    Node *n = node_new(value);
    if (n == NULL) {
        return false;
    }
    Node **link = head;                               // Address of the head pointer.
    while (*link != NULL) {                           // Walk until we find the NULL slot.
        link = &(*link)->next;                        // Address of the current node's next.
    }
    *link = n;                                        // Fill the NULL slot with the new node.
    return true;
}

// FUNCTION: list_find
// Purpose: Return the first node holding `value`, or NULL. O(n).
static Node *list_find(Node *head, int value)
{
    for (Node *cur = head; cur != NULL; cur = cur->next) {
        if (cur->value == value) {
            return cur;
        }
    }
    return NULL;
}

// FUNCTION: list_remove
// Purpose: Unlink and free the first node holding `value`.
//
// The naive version needs a special case for the head and a `prev` pointer:
//     if (head->value == v) { tmp = head; head = head->next; free(tmp); }
//     else { prev = head; while (prev->next && prev->next->value != v) ... }
// The POINTER-TO-POINTER trick (Linus Torvalds' "good taste" example) treats
// the head pointer and every `next` field identically: they are all just
// "a Node * that might need to be rewritten".
static bool list_remove(Node **head, int value)
{
    for (Node **link = head; *link != NULL; link = &(*link)->next) {
        if ((*link)->value == value) {
            Node *victim = *link;                     // Remember the node before unlinking it.
            *link = victim->next;                     // Bypass it: whoever pointed at it now skips it.
            free(victim);                             // Unlinked first, freed second.
            return true;
        }
    }
    return false;                                     // Not found: list unchanged.
}

// FUNCTION: list_reverse
// Purpose: Reverse in place with three pointers, O(n) time, O(1) memory.
//          A favourite interview question.
static void list_reverse(Node **head)
{
    Node *prev = NULL;                                // Reversed part built so far.
    Node *cur = *head;                                // Remaining, not yet reversed part.
    while (cur != NULL) {
        Node *next = cur->next;                       // Save the rest before we cut the link.
        cur->next = prev;                             // Flip this node's arrow backwards.
        prev = cur;                                   // Grow the reversed part by one.
        cur = next;                                   // Continue with the saved rest.
    }
    *head = prev;                                     // The old tail is the new head.
}

static void list_print(const char *label, const Node *head)
{
    printf("%-26s", label);
    for (const Node *cur = head; cur != NULL; cur = cur->next) {
        printf("%d -> ", cur->value);
    }
    printf("NULL\n");
}

// FUNCTION: list_free
// Purpose: Free every node. We must read `next` BEFORE freeing the node;
//          reading cur->next after free(cur) is a use-after-free bug.
static void list_free(Node **head)
{
    Node *cur = *head;
    while (cur != NULL) {
        Node *next = cur->next;                       // Save the link first...
        free(cur);                                    // ...then release the node.
        cur = next;
    }
    *head = NULL;                                     // No dangling pointer left behind.
}

static void step1_linked_list(void)
{
    printf("\n=== STEP 1: Singly Linked List ===\n");
    Node *list = NULL;                                // An empty list is just a NULL head.
    bool ok = true;
    ok = ok && list_push_back(&list, 1);              // `ok &&` stops at the first failure.
    ok = ok && list_push_back(&list, 4);
    ok = ok && list_push_front(&list, 3);
    ok = ok && list_push_back(&list, 5);
    ok = ok && list_push_front(&list, 9);
    if (!ok) {
        puts("out of memory while building the list");
        list_free(&list);
        return;
    }
    list_print("after pushes:", list);
    Node *found = list_find(list, 4);
    printf("find(4): %s, find(7): %s\n", found ? "found" : "missing",
           list_find(list, 7) ? "found" : "missing");
    list_remove(&list, 9);                            // Removing the head: no special case needed.
    list_remove(&list, 4);                            // Removing from the middle.
    printf("remove(42) returned %s\n", list_remove(&list, 42) ? "true" : "false");
    list_print("after removing 9 and 4:", list);
    list_reverse(&list);
    list_print("after reverse:", list);
    list_free(&list);                                 // Every malloc gets its free.
    list_print("after free:", list);
}

// -----------------------------------------------------------------------------
// STEP 2: Stack (LIFO) on a Growable Array
// Last In, First Out: push puts an item on top, pop removes the top item.
// The call stack, undo history, and expression parsers are all stacks.
// We store items in one contiguous array and DOUBLE its capacity when full,
// so the cost of copying averages out to O(1) per push ("amortised O(1)").
// Big-O: push amortised O(1), pop O(1), peek O(1).
// -----------------------------------------------------------------------------
typedef struct {
    char *data;                                       // Heap array of items.
    size_t size;                                      // How many items are in use.
    size_t capacity;                                  // How many items fit before we must grow.
} CharStack;

static bool stack_push(CharStack *s, char item)
{
    if (s->size == s->capacity) {                     // Full: grow before writing.
        size_t new_cap = s->capacity ? s->capacity * 2 : 4;
        char *grown = realloc(s->data, new_cap);      // Temp pointer: on failure the
        if (grown == NULL) {                          // old block is still valid and
            return false;                             // still owned by s->data.
        }
        s->data = grown;
        s->capacity = new_cap;
    }
    s->data[s->size++] = item;                        // Write, then advance the top.
    return true;
}

static bool stack_pop(CharStack *s, char *out)
{
    if (s->size == 0) {
        return false;                                 // Popping an empty stack is an error, not UB.
    }
    *out = s->data[--s->size];                        // Step back, then read the top.
    return true;
}

static bool stack_peek(const CharStack *s, char *out)
{
    if (s->size == 0) {
        return false;
    }
    *out = s->data[s->size - 1];                      // Look without removing.
    return true;
}

static void stack_free(CharStack *s)
{
    free(s->data);
    *s = (CharStack){0};                              // Compound literal resets all fields.
}

// FUNCTION: brackets_balanced
// Purpose: Classic stack application. Push every opener; on every closer the
//          top of the stack must be the matching opener. At the end the
//          stack must be empty.
static bool brackets_balanced(const char *text, bool *out_of_memory)
{
    CharStack s = {0};
    bool balanced = true;
    *out_of_memory = false;
    for (const char *p = text; *p != '\0' && balanced; p++) {
        char c = *p;
        if (c == '(' || c == '[' || c == '{') {
            if (!stack_push(&s, c)) {
                *out_of_memory = true;
                balanced = false;
            }
        } else if (c == ')' || c == ']' || c == '}') {
            char want = (c == ')') ? '(' : (c == ']') ? '[' : '{';
            char top;
            balanced = stack_pop(&s, &top) && top == want; // Empty stack or mismatch fails.
        }                                             // Other characters are ignored.
    }
    char leftover;
    if (balanced && stack_peek(&s, &leftover)) {      // Unclosed opener left over?
        balanced = false;
    }
    stack_free(&s);                                   // Free on every path.
    return balanced;
}

static void step2_stack(void)
{
    printf("\n=== STEP 2: Stack (LIFO) - Balanced Brackets ===\n");
    const char *const samples[] = {"{[()()]}", "a[b{c}d]e", "([)]", "((", "())", ""};
    for (size_t i = 0; i < sizeof samples / sizeof samples[0]; i++) {
        bool oom;
        bool ok = brackets_balanced(samples[i], &oom);
        printf("%-12s -> %s\n", samples[i][0] ? samples[i] : "(empty)",
               oom ? "out of memory" : ok ? "balanced" : "NOT balanced");
    }
}

// -----------------------------------------------------------------------------
// STEP 3: Queue (FIFO) as a Ring Buffer
// First In, First Out: like a line at a shop. Network packets, keyboard
// input and task schedulers all use queues.
// A RING BUFFER is a fixed array whose ends wrap around: `head` is where we
// dequeue, `tail` is where we enqueue, and both advance modulo the capacity.
// No item is ever moved, so every operation is O(1) with zero allocation
// after creation. With a power-of-two capacity, "modulo capacity" becomes the
// cheap bit mask `& (capacity - 1)` from lesson 14.
//
//   capacity 8, after some wraparound:  [ 6 | 7 | _ | _ | _ | 3 | 4 | 5 ]
//                                               ^tail       ^head
// Big-O: enqueue O(1), dequeue O(1), peek O(1).
// -----------------------------------------------------------------------------
typedef struct {
    int *items;
    unsigned capacity;                                // Always a power of two.
    unsigned head;                                    // Index of the oldest item.
    unsigned tail;                                    // Index where the next item goes.
    unsigned count;                                   // Distinguishes "full" from "empty".
} RingQueue;

static bool queue_init(RingQueue *q, unsigned capacity)
{
    *q = (RingQueue){0};
    if (capacity == 0 || (capacity & (capacity - 1u)) != 0) {
        return false;                                 // Reject non-powers of two up front.
    }
    q->items = malloc(capacity * sizeof *q->items);
    if (q->items == NULL) {
        return false;
    }
    q->capacity = capacity;
    return true;
}

static bool queue_push(RingQueue *q, int value)
{
    if (q->count == q->capacity) {
        return false;                                 // Full: refuse instead of overwriting.
    }
    q->items[q->tail] = value;
    q->tail = (q->tail + 1u) & (q->capacity - 1u);    // Wrap from capacity-1 back to 0.
    q->count++;
    return true;
}

static bool queue_pop(RingQueue *q, int *out)
{
    if (q->count == 0) {
        return false;
    }
    *out = q->items[q->head];
    q->head = (q->head + 1u) & (q->capacity - 1u);
    q->count--;
    return true;
}

static void queue_free(RingQueue *q)
{
    free(q->items);
    *q = (RingQueue){0};
}

// A small maze for Breadth-First Search. BFS explores cells in order of
// distance using a FIFO queue, so the first time it reaches the exit it has
// found a SHORTEST path. '#' = wall, 'S' = start, 'E' = exit.
#define MAZE_ROWS 4
#define MAZE_COLS 8
static const char *const maze[MAZE_ROWS] = {
    "S.#.....",
    ".##.###.",
    "....#...",
    ".##...#E",
};

static void bfs_maze(void)
{
    RingQueue q;
    if (!queue_init(&q, 64)) {                        // 64 >= 32 cells: each cell enqueued once.
        puts("queue_init failed");
        return;
    }
    int dist[MAZE_ROWS * MAZE_COLS];                  // Steps from S, or -1 = not visited.
    int parent[MAZE_ROWS * MAZE_COLS];                // Where we came from, to rebuild the path.
    for (int i = 0; i < MAZE_ROWS * MAZE_COLS; i++) {
        dist[i] = -1;
        parent[i] = -1;
    }
    const int start = 0, goal = 3 * MAZE_COLS + 7;    // Cells are numbered row * COLS + col.
    dist[start] = 0;
    queue_push(&q, start);
    const int dr[4] = {-1, 1, 0, 0}, dc[4] = {0, 0, -1, 1}; // Up, down, left, right.
    int cell;
    while (queue_pop(&q, &cell)) {
        int r = cell / MAZE_COLS, c = cell % MAZE_COLS;
        for (int k = 0; k < 4; k++) {
            int nr = r + dr[k], nc = c + dc[k];
            if (nr < 0 || nr >= MAZE_ROWS || nc < 0 || nc >= MAZE_COLS) {
                continue;                             // Outside the grid.
            }
            int next = nr * MAZE_COLS + nc;
            if (maze[nr][nc] == '#' || dist[next] != -1) {
                continue;                             // Wall, or already discovered (closer).
            }
            dist[next] = dist[cell] + 1;
            parent[next] = cell;
            queue_push(&q, next);
        }
    }
    queue_free(&q);

    printf("shortest path S -> E: %d steps\n", dist[goal]);
    char grid[MAZE_ROWS][MAZE_COLS + 1];              // Writable copy to draw the path on.
    for (int r = 0; r < MAZE_ROWS; r++) {
        memcpy(grid[r], maze[r], MAZE_COLS + 1);      // +1 copies the '\0' too.
    }
    for (int at = parent[goal]; at > 0; at = parent[at]) { // Walk back, stop before S.
        grid[at / MAZE_COLS][at % MAZE_COLS] = '*';
    }
    for (int r = 0; r < MAZE_ROWS; r++) {
        printf("  %s\n", grid[r]);
    }
}

static void step3_queue(void)
{
    printf("\n=== STEP 3: Queue (FIFO) as a Ring Buffer ===\n");
    RingQueue q;
    if (!queue_init(&q, 8)) {
        puts("queue_init failed");
        return;
    }
    printf("queue_init(&q, 6) accepted? %s (capacity must be a power of two)\n",
           queue_init(&(RingQueue){0}, 6) ? "yes" : "no");
    for (int v = 1; v <= 6; v++) {
        queue_push(&q, v);                            // Fill slots 0..5.
    }
    int out = 0;                                      // Initialised: pop may fail and not write it.
    printf("dequeued:");
    for (int i = 0; i < 4 && queue_pop(&q, &out); i++) { // Frees slots 0..3; stops if empty.
        printf(" %d", out);
    }
    printf("\n");
    for (int v = 7; v <= 12; v++) {
        queue_push(&q, v);                            // tail runs past 7 and WRAPS to 0.
    }
    printf("after wraparound: head=%u tail=%u count=%u\n", q.head, q.tail, q.count);
    bool pushed = queue_push(&q, 13);                 // Separate statement: see STEP 4's note.
    printf("push(13) when full -> %s\n", pushed ? "ok" : "rejected");
    printf("drain in FIFO order:");
    while (queue_pop(&q, &out)) {
        printf(" %d", out);
    }
    printf("\n");
    queue_free(&q);
    bfs_maze();
}

// -----------------------------------------------------------------------------
// STEP 4: Hash Table with Separate Chaining
// Goal: look up a value by a KEY (here, a string) in O(1) on average.
// 1. A HASH FUNCTION turns the key into a big number (FNV-1a here: simple,
//    fast and well distributed for short strings).
// 2. hash & (bucket_count - 1) picks a bucket (bucket_count is a power of 2).
// 3. Different keys can land in the same bucket (a COLLISION), so each
//    bucket holds a small linked list ("chain") of entries.
// 4. LOAD FACTOR = entries / buckets. When it passes 0.75 we double the
//    buckets and REHASH every entry, keeping the chains short.
// Big-O: put/get/remove O(1) average, O(n) worst case (all keys collide);
// resize O(n) but rare, so amortised O(1).
// Industrial Note: hash tables with attacker-controlled keys (HTTP headers,
// JSON) need a keyed hash such as SipHash, or an attacker can force every key
// into one bucket and turn O(1) into O(n) (a "hash flooding" DoS attack).
// -----------------------------------------------------------------------------
typedef struct Entry {
    char *key;                                        // Owned copy of the key string.
    int value;
    struct Entry *next;                               // Next entry in the same bucket.
} Entry;

typedef struct {
    Entry **buckets;                                  // Array of chain heads.
    size_t bucket_count;                              // Power of two.
    size_t size;                                      // Number of stored entries.
} HashTable;

static uint64_t fnv1a(const char *s)
{
    uint64_t h = UINT64_C(14695981039346656037);      // FNV offset basis.
    for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
        h ^= *p;                                      // Mix in one byte...
        h *= UINT64_C(1099511628211);                 // ...then scramble (unsigned wraps: OK).
    }
    return h;
}

// FUNCTION: str_dup
// Purpose: Heap copy of a string (strdup is POSIX/C23, not C17).
//          The table must own its keys: the caller's buffer may change later.
static char *str_dup(const char *s)
{
    size_t len = strlen(s) + 1;                       // +1 for the terminator.
    char *copy = malloc(len);
    if (copy != NULL) {
        memcpy(copy, s, len);
    }
    return copy;
}

static bool ht_init(HashTable *t, size_t bucket_count)
{
    t->buckets = calloc(bucket_count, sizeof *t->buckets); // calloc: all chains start NULL.
    t->bucket_count = t->buckets ? bucket_count : 0;
    t->size = 0;
    return t->buckets != NULL;
}

static bool ht_resize(HashTable *t, size_t new_count)
{
    Entry **fresh = calloc(new_count, sizeof *fresh);
    if (fresh == NULL) {
        return false;                                 // Old table stays intact and usable.
    }
    for (size_t i = 0; i < t->bucket_count; i++) {
        Entry *e = t->buckets[i];
        while (e != NULL) {
            Entry *next = e->next;                    // Save before relinking.
            size_t idx = (size_t)(fnv1a(e->key) & (new_count - 1u)); // New home.
            e->next = fresh[idx];                     // Move the entry, do not copy it:
            fresh[idx] = e;                           // keys and values stay where they are.
            e = next;
        }
    }
    free(t->buckets);
    t->buckets = fresh;
    t->bucket_count = new_count;
    return true;
}

// FUNCTION: ht_put
// Purpose: Insert key -> value, or update the value if the key exists.
static bool ht_put(HashTable *t, const char *key, int value)
{
    size_t idx = (size_t)(fnv1a(key) & (t->bucket_count - 1u));
    for (Entry *e = t->buckets[idx]; e != NULL; e = e->next) {
        if (strcmp(e->key, key) == 0) {
            e->value = value;                         // Existing key: update in place.
            return true;
        }
    }
    if ((t->size + 1) * 4 > t->bucket_count * 3) {    // Load factor > 0.75? (integer math)
        if (!ht_resize(t, t->bucket_count * 2)) {
            return false;
        }
        idx = (size_t)(fnv1a(key) & (t->bucket_count - 1u)); // Bucket count changed.
    }
    Entry *e = malloc(sizeof *e);
    char *owned = str_dup(key);
    if (e == NULL || owned == NULL) {
        free(e);                                      // free(NULL) is a safe no-op,
        free(owned);                                  // so partial failure is easy to undo.
        return false;
    }
    e->key = owned;
    e->value = value;
    e->next = t->buckets[idx];                        // Insert at the chain head: O(1).
    t->buckets[idx] = e;
    t->size++;
    return true;
}

static bool ht_get(const HashTable *t, const char *key, int *out)
{
    size_t idx = (size_t)(fnv1a(key) & (t->bucket_count - 1u));
    for (const Entry *e = t->buckets[idx]; e != NULL; e = e->next) {
        if (strcmp(e->key, key) == 0) {
            *out = e->value;
            return true;
        }
    }
    return false;
}

static bool ht_remove(HashTable *t, const char *key)
{
    size_t idx = (size_t)(fnv1a(key) & (t->bucket_count - 1u));
    for (Entry **link = &t->buckets[idx]; *link != NULL; link = &(*link)->next) {
        if (strcmp((*link)->key, key) == 0) {         // Same pointer-to-pointer trick as STEP 1.
            Entry *victim = *link;
            *link = victim->next;
            free(victim->key);                        // Free what the entry owns...
            free(victim);                             // ...then the entry itself.
            t->size--;
            return true;
        }
    }
    return false;
}

static void ht_print(const HashTable *t)
{
    size_t longest = 0;
    for (size_t i = 0; i < t->bucket_count; i++) {
        size_t len = 0;
        printf("  bucket %2zu:", i);
        for (const Entry *e = t->buckets[i]; e != NULL; e = e->next) {
            printf(" [%s=%d]", e->key, e->value);
            len++;
        }
        printf("\n");
        longest = len > longest ? len : longest;
    }
    printf("  size=%zu buckets=%zu load=%.2f longest chain=%zu\n", t->size,
           t->bucket_count, (double)t->size / (double)t->bucket_count, longest);
}

static void ht_free(HashTable *t)
{
    for (size_t i = 0; i < t->bucket_count; i++) {
        Entry *e = t->buckets[i];
        while (e != NULL) {
            Entry *next = e->next;
            free(e->key);
            free(e);
            e = next;
        }
    }
    free(t->buckets);
    *t = (HashTable){0};
}

static void step4_hash_table(void)
{
    printf("\n=== STEP 4: Hash Table (word counter) ===\n");
    HashTable t;
    if (!ht_init(&t, 4)) {                            // Start tiny so we SEE it resize.
        puts("ht_init failed");
        return;
    }
    const char *const words[] = {"the", "quick", "brown", "fox", "jumps", "over",
                                 "the", "lazy", "dog", "the", "fox"};
    for (size_t i = 0; i < sizeof words / sizeof words[0]; i++) {
        int count = 0;
        ht_get(&t, words[i], &count);                 // Missing key leaves count at 0.
        if (!ht_put(&t, words[i], count + 1)) {
            puts("out of memory");
            break;
        }
        if (i == 2) {
            printf("after 3 words (before any resize):\n");
            ht_print(&t);
        }
    }
    printf("after all %zu words (table grew automatically):\n", sizeof words / sizeof words[0]);
    ht_print(&t);
    int n = 0;
    // Call ht_get in its OWN statement before printing n. The order in which
    // function arguments are evaluated is unspecified, so in
    //     printf("%s %d", ht_get(&t, "the", &n) ? "found" : "missing", n);
    // gcc happens to read n BEFORE ht_get writes it and prints 0, clang prints
    // 3. A semicolon is a sequence point: everything before it is finished.
    bool has_the = ht_get(&t, "the", &n);
    printf("get(\"the\") -> %s %d\n", has_the ? "found" : "missing", n);
    printf("get(\"cat\") -> %s\n", ht_get(&t, "cat", &n) ? "found" : "missing");
    bool removed_fox = ht_remove(&t, "fox");          // Mutating calls get their own statements.
    bool removed_cat = ht_remove(&t, "cat");
    printf("remove(\"fox\") -> %s, remove(\"cat\") -> %s\n",
           removed_fox ? "true" : "false", removed_cat ? "true" : "false");
    printf("after removing fox:\n");
    ht_print(&t);
    ht_free(&t);
}

// -----------------------------------------------------------------------------
// STEP 5: Choosing a Structure
// Need                                  | Reach for
// --------------------------------------+------------------------------------
// Ordered sequence, index access        | dynamic array (default choice!)
// Undo, parsing, depth-first search     | stack (array-backed)
// Producer/consumer, breadth-first      | ring-buffer queue
// Lookup by key                         | hash table
// Frequent splicing, stable addresses   | linked list
// Sorted order + range queries          | balanced tree / sorted array + bsearch
// Industrial Note: measure before choosing. Contiguous memory is so much
// friendlier to CPU caches and prefetchers that an O(n) scan of a small array
// often beats an O(1) hash lookup or an O(log n) tree walk.
// -----------------------------------------------------------------------------
static void step5_summary(void)
{
    printf("\n=== STEP 5: Big-O Summary ===\n");
    printf("%-12s %-10s %-10s %-10s\n", "structure", "insert", "lookup", "remove");
    printf("%-12s %-10s %-10s %-10s\n", "array", "O(1)*", "O(n)", "O(n)");
    printf("%-12s %-10s %-10s %-10s\n", "list", "O(1) head", "O(n)", "O(n)");
    printf("%-12s %-10s %-10s %-10s\n", "stack", "O(1)*", "top O(1)", "O(1)");
    printf("%-12s %-10s %-10s %-10s\n", "ring queue", "O(1)", "front O(1)", "O(1)");
    printf("%-12s %-10s %-10s %-10s\n", "hash table", "O(1)*", "O(1) avg", "O(1) avg");
    printf("* amortised: an occasional O(n) grow is spread over many cheap operations\n");
}

int main(void)
{
    step1_linked_list();
    step2_stack();
    step3_queue();
    step4_hash_table();
    step5_summary();
    return EXIT_SUCCESS;
}

// -----------------------------------------------------------------------------
// TRY IT YOURSELF
// 1. Add a `tail` pointer to the list so push_back becomes O(1). Which
//    functions must now update it?
// 2. Write list_middle() that finds the middle node in ONE pass using a slow
//    pointer (1 step) and a fast pointer (2 steps). Same trick detects cycles.
// 3. Make the ring queue overwrite the oldest item when full (log buffers do).
// 4. Add ht_shrink: halve the buckets when the load factor drops below 0.25.
// 5. Replace FNV-1a with `h = h * 31 + c` and compare the longest chain.
// -----------------------------------------------------------------------------
