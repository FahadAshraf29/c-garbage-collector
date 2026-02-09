# C Object Manager (Reference Counting + Copying Compaction)

This repository contains a small **object manager** written in **C** that simulates a managed heap inside a fixed-size memory pool.  
It is designed to demonstrate systems concepts such as:

- manual memory management at the byte level
- **stable handles** (references) vs raw pointers
- **reference counting**
- **copying garbage collection** (compaction into a second semi-space)
- diagnostics and observability (`dumpPool`)

> **Why this exists:** in real systems, memory allocators and garbage collectors must track objects, decide what is still live, and reclaim space.  
> This project implements a minimal version of that idea inside a single module.

---

## High-level design

### Memory model: two semi-spaces

The manager allocates two buffers of size `MEMORY_SIZE`:

- **active** buffer: where allocations happen now
- **inactive** buffer: used during compaction

When the active buffer does not have enough contiguous space for a new allocation, the manager runs a **copying compaction**:

1. Find all objects whose `refCnt > 0` (live objects)
2. Copy live objects from **active → inactive** contiguously
3. Update each object's `offset` to its new location
4. Drop all metadata entries with `refCnt == 0`
5. Swap buffers (inactive becomes the new active buffer)

This is similar to a classic *semi-space copying collector*.

---

## Public API

All functionality is exposed via `include/ObjectManager.h`.

### Lifecycle

- `void initPool(void);`  
  Allocates the two internal buffers and resets metadata.

- `void destroyPool(void);`  
  Frees buffers and metadata. Call this before exit.

### Allocation

- `Ref insertObject(ulong size);`  
  Allocates `size` bytes from the pool and returns a **handle** (`Ref`).  
  - Returns `NULL_REF` when:
    - `size == 0`
    - `size > MEMORY_SIZE`
    - insufficient memory even after compaction
  - New objects start with `refCnt = 1`.

### Access

- `void* retrieveObject(Ref ref);`  
  Returns a pointer to the object's bytes in the **active** buffer, or `NULL` if:
  - the ref doesn't exist
  - the ref has been dropped to 0 (and collected)

⚠️ **Important:** pointers returned by `retrieveObject()` may become invalid after a later compaction.  
Always store `Ref` values as your stable identifiers.

### Reference counting

- `void addReference(Ref ref);`  
  Increments `refCnt` for a live object.

- `void dropReference(Ref ref);`  
  Decrements `refCnt`. When it reaches 0, the object becomes **eligible for collection**.  
  Memory is reclaimed during the next compaction (which runs automatically when needed).

### Diagnostics

- `void dumpPool(void);`  
  Prints:
  - `MEMORY_SIZE`
  - `usedBytes` (current bump-pointer position)
  - count of live objects
  - count of dead metadata entries
  - per-object details: ref, offset, size, refCnt, and computed pointer address

---

## Project structure

```
.
├── include/
│   └── ObjectManager.h
├── src/
│   └── ObjectManager.c
├── examples/
│   └── object_manager_demo.c
├── Makefile
└── README.md
```

- **`src/ObjectManager.c`** contains the full implementation.
- **`examples/object_manager_demo.c`** is a runnable demo that:
  - allocates objects
  - writes data into them
  - drops references to make some objects collectible
  - forces a compaction by attempting a large allocation

---

## Build and run

### Linux / macOS / WSL

```bash
make
./bin/object_manager_demo
```

### Clean build artifacts

```bash
make clean
```

### Windows notes

If you're on Windows PowerShell and `make` isn't available:
- Recommended: use **WSL** (Ubuntu) and run the Linux instructions above.
- Alternative: install **MinGW-w64** and compile manually:

```powershell
gcc -std=c11 -O2 -Wall -Wextra -Iinclude examples/object_manager_demo.c src/ObjectManager.c -o object_manager_demo.exe
./object_manager_demo.exe
```

---

## Behavior and guarantees

- The pool is a **fixed maximum size**: `MEMORY_SIZE`.
- Allocation is **fast** (bump-pointer) until compaction is required.
- Compaction copies only **live objects** (`refCnt > 0`) and discards dead objects.
- `Ref` values are stable for the life of the object.
- Raw pointers are **not** stable across compaction events.

---

## Added improvements vs typical coursework versions

This implementation focuses on correctness and usability:

- correct byte-wise buffer allocation (`malloc(MEMORY_SIZE)`)
- correct compaction semantics (copy from old active → new active)
- no freeing NULL-after-nullifying mistakes
- safe metadata cleanup (dead entries removed during GC)
- descriptive diagnostics output
- clean repo layout (`src/`, `include/`, `examples/`)
- portable Makefile and `.gitignore`

---

## License

You can use this code freely for learning and portfolio purposes.

---

