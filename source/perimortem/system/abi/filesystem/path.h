// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_SYSTEM_FILESYSTEM_PATH_H
#define PERIMORTEM_SYSTEM_FILESYSTEM_PATH_H

#include "perimortem/memory/abi/allocator/arena.h"
#include "perimortem/system/abi/filesystem/view/path.h"

// Decodes an anchored path into caller storage, including its terminator. The returned Path View
// uses that storage. Invalid input or insufficient space returns an empty record and leaves the
// destination intact. Keep the input and destination disjoint during decoding.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_filesystem_view_path perimortem_filesystem_path_static_decode(
    perimortem_view_bytes source,
    perimortem_access_bytes destination);

typedef struct perimortem_filesystem_path_thread {
  alignas(8) U8 storage[24];
} perimortem_filesystem_path_thread;

typedef struct perimortem_filesystem_path_global {
  alignas(8) U8 storage[24];
} perimortem_filesystem_path_global;

typedef struct perimortem_filesystem_path_managed {
  alignas(8) U8 storage[16 + 2 * sizeof(void*)];
} perimortem_filesystem_path_managed;

// Decode constructs a Path in an unused destination and returns one on success. Failure returns
// zero and leaves the destination untouched. Keep the record at its original address until destroy.
// Keep Thread paths on their allocating thread. Global paths may be shared across threads with
// synchronization. Destroy Managed paths before resetting or destroying their Arena.
C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_filesystem_path_thread_decode(
    perimortem_view_bytes source,
    perimortem_filesystem_path_thread* destination);
C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_filesystem_path_global_decode(
    perimortem_view_bytes source,
    perimortem_filesystem_path_global* destination);
C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_filesystem_path_managed_decode(
    perimortem_view_bytes source,
    perimortem_arena* arena,
    perimortem_filesystem_path_managed* destination);

// These operations require a constructed Path. Use get_view to read the native UTF-8 bytes.
// Mutating or destroying a Path invalidates its Views. Append returns zero for an invalid suffix
// and preserves the Path. Detach stops at the filesystem root. Copy constructs a new Path from a
// View using the destination's storage policy. Copy and move require a distinct unused destination.
// Assignment requires a constructed destination. Managed assignment retains its Arena. Move and
// move assignment release the source record for reuse, and destroy releases its record for reuse.
#define PERIMORTEM_DECLARE_OWNED_PATH(path)                                                 \
  C_LINKAGE EXPORTED(PERIMORTEM)                                                            \
  perimortem_filesystem_view_path path##_get_view(const path* location);                    \
  C_LINKAGE EXPORTED(PERIMORTEM)                                                            \
  U8 path##_append(path* location, perimortem_view_bytes suffix);                           \
  C_LINKAGE EXPORTED(PERIMORTEM) void path##_detach(                                        \
      path* location, ABI_CONTRACT(Count, U64) layers);                                     \
  C_LINKAGE EXPORTED(PERIMORTEM) void path##_move(path* source, path* destination);         \
  C_LINKAGE EXPORTED(PERIMORTEM)                                                            \
  perimortem_view_bytes path##_get_native(const path* location);                            \
  C_LINKAGE EXPORTED(PERIMORTEM)                                                            \
  U8 path##_equal(const path* left, const path* right);                                     \
  C_LINKAGE EXPORTED(PERIMORTEM) void path##_assign(path* destination, const path* source); \
  C_LINKAGE EXPORTED(PERIMORTEM) void path##_move_assign(path* destination, path* source);  \
  C_LINKAGE EXPORTED(PERIMORTEM) void path##_destroy(path* location);

PERIMORTEM_DECLARE_OWNED_PATH(perimortem_filesystem_path_thread)
PERIMORTEM_DECLARE_OWNED_PATH(perimortem_filesystem_path_global)
PERIMORTEM_DECLARE_OWNED_PATH(perimortem_filesystem_path_managed)

#undef PERIMORTEM_DECLARE_OWNED_PATH

C_LINKAGE EXPORTED(PERIMORTEM) void perimortem_filesystem_path_thread_copy(
    perimortem_filesystem_view_path source,
    perimortem_filesystem_path_thread* destination);
C_LINKAGE EXPORTED(PERIMORTEM) void perimortem_filesystem_path_global_copy(
    perimortem_filesystem_view_path source,
    perimortem_filesystem_path_global* destination);
C_LINKAGE EXPORTED(PERIMORTEM) void perimortem_filesystem_path_managed_copy(
    perimortem_filesystem_view_path source,
    perimortem_arena* arena,
    perimortem_filesystem_path_managed* destination);

// Returns the Arena that supplies a Managed Path's byte storage.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_arena* perimortem_filesystem_path_managed_get_arena(
    const perimortem_filesystem_path_managed* location);

#endif
