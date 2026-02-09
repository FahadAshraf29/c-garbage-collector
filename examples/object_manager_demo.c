#include <stdio.h>
#include <string.h>
#include "ObjectManager.h"

/*
 * Demo program:
 *  - allocates a few objects
 *  - writes data into them
 *  - manipulates references
 *  - triggers compaction by allocating big blocks
 *
 * Run:
 *   make
 *   ./bin/object_manager_demo
 */

static void write_string(Ref r, const char *s) {
    char *p = (char*)retrieveObject(r);
    if (!p) {
        printf("Ref %lu is not retrievable\n", r);
        return;
    }
    /* ensure null terminator within allocated size */
    strncpy(p, s, 63);
    p[63] = '\0';
}

int main(void)
{
    initPool();

    printf("Allocating small objects...\n");
    Ref a = insertObject(64);
    Ref b = insertObject(64);
    Ref c = insertObject(64);

    write_string(a, "alpha");
    write_string(b, "bravo");
    write_string(c, "charlie");

    addReference(b); /* b now has refCnt 2 */

    dumpPool();

    printf("\nDropping one reference to b, and all references to c...\n");
    dropReference(b); /* b back to 1 */
    dropReference(c); /* c to 0 (eligible for GC) */

    dumpPool();

    printf("\nForcing compaction by allocating a large block...\n");
    Ref big = insertObject(MEMORY_SIZE / 2);
    if (big == NULL_REF) {
        printf("Failed to allocate large block.\n");
    } else {
        printf("Allocated big block: %lu\n", big);
        memset(retrieveObject(big), 0xAB, (size_t)(MEMORY_SIZE/2));
    }

    dumpPool();

    printf("\nTrying to retrieve c after compaction (should be NULL): %p\n", retrieveObject(c));

    destroyPool();
    return 0;
}
