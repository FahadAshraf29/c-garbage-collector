#ifndef OBJECT_MANAGER_H
#define OBJECT_MANAGER_H

/*
 * Object Manager (C) — a tiny "managed heap" with reference counting and compaction.
 *
 * Public interface:
 *  - initPool / destroyPool: lifecycle
 *  - insertObject: allocate a block and get a Ref handle
 *  - retrieveObject: get a pointer to the block (valid until the next compaction)
 *  - addReference / dropReference: manage reference counts
 *  - dumpPool: print diagnostics about live objects and the heap
 *
 * Notes:
 *  - The pool is a fixed-size buffer (MEMORY_SIZE bytes).
 *  - When the pool runs out of space, the manager compacts *live* objects
 *    into a second buffer (copying GC). Dead objects (refCnt == 0) are discarded.
 *  - Any pointer returned by retrieveObject() can become invalid after a compaction.
 *    Keep the Ref, not the raw pointer.
 */

#include <stddef.h>

#ifndef MEMORY_SIZE
#define MEMORY_SIZE (1024u * 512u)
#endif

#define NULL_REF 0ul

typedef unsigned long Ref;
typedef unsigned long ulong;

/* Allocate `size` bytes inside the pool and return a stable handle (Ref).
 * Returns NULL_REF on failure (size too large, or out of memory even after GC).
 * The new object starts with refCnt = 1.
 */
Ref insertObject(ulong size);

/* Get a pointer to the object for a given Ref.
 * Returns NULL if ref doesn't exist (or was dropped to 0 and collected).
 * Warning: returned pointer may become invalid after a future compaction.
 */
void *retrieveObject(Ref ref);

/* Increment reference count for an object ref (no-op if ref doesn't exist). */
void addReference(Ref ref);

/* Decrement reference count for an object ref.
 * When the count reaches 0, the object becomes eligible for collection.
 * Actual memory is reclaimed during the next compaction (triggered automatically
 * when allocation runs out of space).
 */
void dropReference(Ref ref);

/* Initialize / destroy the pool. Must call initPool() before any other function. */
void initPool(void);
void destroyPool(void);

/* Print info about live objects and current heap usage. */
void dumpPool(void);

#endif /* OBJECT_MANAGER_H */
