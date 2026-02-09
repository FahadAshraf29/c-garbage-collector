#include "ObjectManager.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>

typedef unsigned char uchar;

typedef struct Node Node;
struct Node {
    Ref   id;
    ulong size;
    long  refCnt;
    ulong offset;   /* byte offset into active buffer */
    Node *next;
};

/* Two-space copying collector buffers */
static uchar *bufA = NULL;
static uchar *bufB = NULL;
static uchar *active = NULL;
static uchar *inactive = NULL;

static ulong usedBytes = 0;
static Ref nextId = 1;

static Node *head = NULL;

static Node* findNode(Ref ref);
static void  freeAllNodes(void);
static void  collectAndCompact(void);
static void  removeDeadMetadata(void);

void initPool(void)
{
    /* idempotency is not required, but we assert a clean state */
    assert(bufA == NULL && bufB == NULL);
    assert(active == NULL && inactive == NULL);
    assert(head == NULL);
    assert(usedBytes == 0);

    bufA = (uchar*)malloc(MEMORY_SIZE);
    bufB = (uchar*)malloc(MEMORY_SIZE);
    assert(bufA != NULL && bufB != NULL);

    active = bufA;
    inactive = bufB;
    usedBytes = 0;
    nextId = 1;
}

void destroyPool(void)
{
    freeAllNodes();
    free(bufA);
    free(bufB);

    bufA = bufB = NULL;
    active = inactive = NULL;
    usedBytes = 0;
    nextId = 1;
}

Ref insertObject(ulong size)
{
    if (size == 0 || size > MEMORY_SIZE) {
        return NULL_REF;
    }

    /* If not enough room, run GC/compaction and retry once */
    if (usedBytes + size > MEMORY_SIZE) {
        collectAndCompact();
    }

    if (usedBytes + size > MEMORY_SIZE) {
        return NULL_REF;
    }

    Node *n = (Node*)malloc(sizeof(Node));
    if (!n) return NULL_REF;

    n->id = nextId++;
    n->size = size;
    n->refCnt = 1;
    n->offset = usedBytes;

    /* prepend */
    n->next = head;
    head = n;

    /* memory contents are left uninitialized by default
       (callers can memset via retrieveObject if desired) */
    usedBytes += size;

    return n->id;
}

void *retrieveObject(Ref ref)
{
    if (ref == NULL_REF) return NULL;

    Node *n = findNode(ref);
    if (!n) return NULL;
    if (n->refCnt <= 0) return NULL;

    assert(n->offset + n->size <= MEMORY_SIZE);
    return (void*)(active + n->offset);
}

void addReference(Ref ref)
{
    if (ref == NULL_REF) return;
    Node *n = findNode(ref);
    if (!n) return;
    if (n->refCnt <= 0) return;

    n->refCnt += 1;
}

void dropReference(Ref ref)
{
    if (ref == NULL_REF) return;
    Node *n = findNode(ref);
    if (!n) return;
    if (n->refCnt <= 0) return;

    n->refCnt -= 1;

    /* If it reaches 0, we keep metadata for now.
       It becomes eligible for collection on next GC.
       This makes dropReference O(1) and keeps retrieveObject safe. */
}

void dumpPool(void)
{
    printf("=== Object Manager Dump ===\n");
    printf("MEMORY_SIZE: %u bytes\n", (unsigned)MEMORY_SIZE);
    printf("Used bytes : %lu\n", usedBytes);

    ulong liveBytes = 0;
    int liveCount = 0;
    int deadCount = 0;

    for (Node *c = head; c; c = c->next) {
        if (c->refCnt > 0) {
            liveCount++;
            liveBytes += c->size;
        } else {
            deadCount++;
        }
    }

    printf("Live objects: %d\n", liveCount);
    printf("Dead metadata entries (eligible for GC): %d\n", deadCount);
    printf("Live bytes (sum of sizes): %lu\n", liveBytes);
    printf("Active buffer address: %p\n", (void*)active);

    puts("Objects:");
    for (Node *c = head; c; c = c->next) {
        if (c->refCnt <= 0) continue;
        printf("  Ref=%lu  offset=%lu  size=%lu  refCnt=%ld  ptr=%p\n",
               c->id, c->offset, c->size, c->refCnt, (void*)(active + c->offset));
    }
    printf("===========================\n");
}

/* ---------------- internal helpers ---------------- */

static Node* findNode(Ref ref)
{
    for (Node *c = head; c; c = c->next) {
        if (c->id == ref) return c;
    }
    return NULL;
}

static void freeAllNodes(void)
{
    Node *c = head;
    while (c) {
        Node *next = c->next;
        free(c);
        c = next;
    }
    head = NULL;
}

static void removeDeadMetadata(void)
{
    Node *c = head;
    Node *prev = NULL;

    while (c) {
        if (c->refCnt <= 0) {
            Node *toFree = c;
            if (prev) prev->next = c->next;
            else head = c->next;
            c = c->next;
            free(toFree);
        } else {
            prev = c;
            c = c->next;
        }
    }
}

static int compareOffsets(const void *a, const void *b)
{
    const Node *na = *(const Node* const*)a;
    const Node *nb = *(const Node* const*)b;
    if (na->offset < nb->offset) return -1;
    if (na->offset > nb->offset) return 1;
    return 0;
}

static void collectAndCompact(void)
{
    /* Copy live objects from active -> inactive in order of current offsets */
    /* Build an array of live nodes to sort */
    int liveCount = 0;
    for (Node *c = head; c; c = c->next) {
        if (c->refCnt > 0) liveCount++;
    }

    if (liveCount == 0) {
        /* Everything dead: reset heap and free metadata */
        removeDeadMetadata();
        usedBytes = 0;
        /* swap buffers anyway to keep behavior consistent */
        uchar *tmp = active; active = inactive; inactive = tmp;
        return;
    }

    Node **arr = (Node**)malloc(sizeof(Node*) * (size_t)liveCount);
    if (!arr) {
        /* If we can't allocate the helper array, fall back to "no compaction".
           Allocation will likely fail soon; return without changing state. */
        return;
    }

    int i = 0;
    for (Node *c = head; c; c = c->next) {
        if (c->refCnt > 0) arr[i++] = c;
    }

    qsort(arr, (size_t)liveCount, sizeof(Node*), compareOffsets);

    ulong newUsed = 0;
    for (i = 0; i < liveCount; i++) {
        Node *n = arr[i];
        assert(n->offset + n->size <= MEMORY_SIZE);
        memcpy(inactive + newUsed, active + n->offset, n->size);
        n->offset = newUsed;
        newUsed += n->size;
    }

    free(arr);

    /* Remove dead entries from metadata list */
    removeDeadMetadata();

    /* Swap buffers: inactive becomes new active */
    uchar *tmp = active;
    active = inactive;
    inactive = tmp;
    usedBytes = newUsed;
}
