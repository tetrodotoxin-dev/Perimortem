// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_MEMORY_ALLOCATOR_H
#define PERIMORTEM_MEMORY_ALLOCATOR_H

#include "toolchain/toolchain.h"

// An allocator supplies storage to containers through its context. Several containers can use the
// same allocator. Keep one owning record and destroy it after destroying those containers and
// releasing any blocks acquired directly. Copies can supply storage while the owner is alive.
typedef struct perimortem_allocator {
  void* context;

  // Supplies a block with at least the requested bytes and writes its usable byte count. The
  // request is positive, alignment is a positive power of two, and live blocks must be disjoint.
  // Returning null is fatal to the container.
  U8* (*allocate)(
      void* context,
      ABI_CONTRACT(Count, U64) requested,
      ABI_CONTRACT(Count, U64) alignment,
      ABI_CONTRACT(Count, U64) * capacity);

  // Receives the allocation address, usable byte count and original alignment. Arena providers can
  // defer release until the complete Arena is reclaimed.
  void (*release)(
      void* context,
      U8* data,
      ABI_CONTRACT(Count, U64) capacity,
      ABI_CONTRACT(Count, U64) alignment);

  // Selects capacity in bytes. Return at least required. Null selects doubling.
  ABI_CONTRACT(Count, U64) (*growth)(
      void* context,
      ABI_CONTRACT(Count, U64) current,
      ABI_CONTRACT(Count, U64) required,
      ABI_CONTRACT(Count, U64) initial);

  // Cleans up the provider and releases any storage it owns for its context. Use null for a
  // provider that needs no cleanup.
  void (*destroy)(void* context);
} perimortem_allocator;

// Uses the process heap, so allocations can be transferred to another thread for release.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_allocator perimortem_allocator_global(void);

// Allocates and releases blocks on the calling thread. Keep each allocation on its original thread.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_allocator perimortem_allocator_thread(void);

// Creates an Arena that supplies storage on its creating thread. Destroying the allocator on that
// thread releases the Arena and all of its pages.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_allocator perimortem_allocator_arena(void);

// Clears the owning record and invokes its destroy callback when supplied. A null pointer or an
// already cleared record does nothing.
C_LINKAGE EXPORTED(PERIMORTEM) void perimortem_allocator_destroy(perimortem_allocator* allocator);

#endif
