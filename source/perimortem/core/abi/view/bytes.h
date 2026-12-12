// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_CORE_VIEW_BYTES_H
#define PERIMORTEM_CORE_VIEW_BYTES_H

#include "toolchain/toolchain.h"

// A byte View reads a contiguous range without copying it. The empty View has a null pointer and
// zero size. An optional View with a null pointer and nonzero size is absent. Operations on a View
// require a present value. Relocating or releasing the storage invalidates every copy.
typedef struct perimortem_view_bytes {
  const U8* data;
  Count size;
} perimortem_view_bytes;

// Creates a View of the supplied storage. A null pointer with nonzero size returns the absent
// record with size one. A zero size returns the empty View.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_view_bytes perimortem_view_bytes_create(const U8* data, Count size);

C_LINKAGE EXPORTED(PERIMORTEM) const U8* perimortem_view_bytes_get_data(perimortem_view_bytes view);

C_LINKAGE EXPORTED(PERIMORTEM)
Count perimortem_view_bytes_get_size(perimortem_view_bytes view);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_view_bytes_is_empty(perimortem_view_bytes view);

// Indexing returns zero outside the range, so callers that need to distinguish a stored zero can
// check the index against the size.
C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_view_bytes_get(perimortem_view_bytes view, Count index);

// A slice clamps `size` to the bytes available from `start`. A start outside the range returns the
// empty View.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_view_bytes
    perimortem_view_bytes_slice(perimortem_view_bytes view, Count start, Count size);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_view_bytes_equal(perimortem_view_bytes left, perimortem_view_bytes right);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_view_bytes_not_equal(perimortem_view_bytes left, perimortem_view_bytes right);

#endif
