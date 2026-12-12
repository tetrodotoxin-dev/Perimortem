// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_CORE_ACCESS_BYTES_H
#define PERIMORTEM_CORE_ACCESS_BYTES_H

#include "perimortem/core/abi/view/bytes.h"

// A byte Access gives writable access to a contiguous range. An empty Access keeps a nonnull
// address and has zero size. A null pointer represents an absent optional Access at any size.
// Operations on an Access require a present value. Relocating or releasing the storage invalidates
// every copy.
typedef struct perimortem_access_bytes {
  U8* data;
  Count size;
} perimortem_access_bytes;

// Creates an Access to the supplied storage. A null pointer returns an absent Access with zero
// size.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_access_bytes perimortem_access_bytes_create(U8* data, Count size);

C_LINKAGE EXPORTED(PERIMORTEM)
U8* perimortem_access_bytes_get_data(perimortem_access_bytes access);

C_LINKAGE EXPORTED(PERIMORTEM)
Count perimortem_access_bytes_get_size(perimortem_access_bytes access);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_access_bytes_is_empty(perimortem_access_bytes access);

// Returns the address of the indexed byte or null outside the range.
C_LINKAGE EXPORTED(PERIMORTEM)
U8* perimortem_access_bytes_get(perimortem_access_bytes access, Count index);

// A slice clamps `size` to the bytes available from `start`. A start outside the range returns an
// empty Access that retains `access.data`.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_access_bytes
    perimortem_access_bytes_slice(perimortem_access_bytes access, Count start, Count size);

// The returned View reads through `access.data`, so it sees later writes to the same bytes. When
// `access.size` is zero, the result is the empty View.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_view_bytes perimortem_access_bytes_get_view(perimortem_access_bytes access);

#endif
