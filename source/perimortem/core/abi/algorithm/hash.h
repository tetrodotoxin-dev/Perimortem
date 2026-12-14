// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_CORE_ALGORITHM_HASH_H
#define PERIMORTEM_CORE_ALGORITHM_HASH_H

#include "perimortem/core/abi/view/bytes.h"

// Hash produces 64 bit values for runtime lookup. These values can change between releases.
C_LINKAGE EXPORTED(PERIMORTEM)
U64 perimortem_hash_bytes(perimortem_view_bytes source);

#define PERIMORTEM_DECLARE_HASH(type, suffix) \
  C_LINKAGE EXPORTED(PERIMORTEM)              \
  U64 perimortem_hash_##suffix(type value);

PERIMORTEM_DECLARE_HASH(U8, u8)
PERIMORTEM_DECLARE_HASH(U16, u16)
PERIMORTEM_DECLARE_HASH(U32, u32)
PERIMORTEM_DECLARE_HASH(U64, u64)
PERIMORTEM_DECLARE_HASH(S8, s8)
PERIMORTEM_DECLARE_HASH(S16, s16)
PERIMORTEM_DECLARE_HASH(S32, s32)
PERIMORTEM_DECLARE_HASH(S64, s64)
PERIMORTEM_DECLARE_HASH(ABI_CONTRACT(Count, U64), count)

#undef PERIMORTEM_DECLARE_HASH

// Hashes the address for runtime lookup by object identity. The object itself is never read.
C_LINKAGE EXPORTED(PERIMORTEM)
U64 perimortem_hash_pointer(const void* value);

// Mixes the next hash before combining it with the first. Composite keys must use the same field
// order on insertion and lookup.
C_LINKAGE EXPORTED(PERIMORTEM)
U64 perimortem_hash_rehash(U64 hash, U64 next);

#endif
