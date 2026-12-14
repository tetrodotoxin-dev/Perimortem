// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_MEMORY_CONTAINER_BYTES_H
#define PERIMORTEM_MEMORY_CONTAINER_BYTES_H

#include "perimortem/memory/abi/allocator.h"
#include "perimortem/memory/abi/container/resizable.h"

// Bytes stores a mutable byte range using the supplied allocator. Initialize the record once and
// keep it at its original address until destruction. Views and Accesses describe the current
// storage and can be invalidated by a change in size or capacity.
typedef struct perimortem_bytes {
  alignas(8) U8 storage[56];
} perimortem_bytes;

// Initializes an empty container in unused storage. Returns zero if either required callback is
// missing. The caller retains ownership of the allocator and destroys it after the container.
C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_bytes_initialize(perimortem_bytes* destination, perimortem_allocator allocator);

C_LINKAGE EXPORTED(PERIMORTEM) void perimortem_bytes_destroy(perimortem_bytes* bytes);

C_LINKAGE EXPORTED(PERIMORTEM) ABI_CONTRACT(Count, U64)
    perimortem_bytes_get_size(const perimortem_bytes* bytes);

C_LINKAGE EXPORTED(PERIMORTEM) ABI_CONTRACT(Count, U64)
    perimortem_bytes_get_capacity(const perimortem_bytes* bytes);

C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_view_bytes perimortem_bytes_get_view(const perimortem_bytes* bytes);

// Access is absent until the allocator has provided storage. Clearing a reserved container
// preserves the address and returns an empty Access.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_option_access_bytes perimortem_bytes_get_access(perimortem_bytes* bytes);

// Shares this Bytes record with callers that need to resize a destination. Its callbacks use the
// record's address and remain valid until the record is destroyed.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_resizable_bytes perimortem_bytes_get_resizable(perimortem_bytes* bytes);

// Resize preserves the retained prefix and zeroes new bytes. Forgetful resize lets callers
// overwrite every byte. Both operations return a writable address even at zero size.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_access_bytes perimortem_bytes_resize(
    perimortem_bytes* bytes,
    ABI_CONTRACT(Count, U64) size);

C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_access_bytes perimortem_bytes_forgetful_resize(
    perimortem_bytes* bytes,
    ABI_CONTRACT(Count, U64) size);

C_LINKAGE EXPORTED(PERIMORTEM) void perimortem_bytes_clear(perimortem_bytes* bytes);
C_LINKAGE EXPORTED(PERIMORTEM) void perimortem_bytes_reset(perimortem_bytes* bytes);

// Copies or appends source. Source can refer to values already in the container.
C_LINKAGE EXPORTED(PERIMORTEM) void perimortem_bytes_copy(
    perimortem_bytes* bytes,
    perimortem_view_bytes source);
C_LINKAGE EXPORTED(PERIMORTEM) void perimortem_bytes_concat(
    perimortem_bytes* bytes,
    perimortem_view_bytes source);

#endif
