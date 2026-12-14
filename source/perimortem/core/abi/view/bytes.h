// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_CORE_VIEW_BYTES_H
#define PERIMORTEM_CORE_VIEW_BYTES_H

#include "perimortem/core/abi/storage/option.h"

// A byte View reads a contiguous range without copying it. Every View has an address, including the
// empty View, which has zero size. Relocating or releasing storage invalidates its Views.
typedef struct perimortem_view_bytes {
  const U8* data;
  ABI_CONTRACT(Count, U64) size;
} perimortem_view_bytes;

// Creates a View of the supplied storage. A zero size produces the empty View. A null pointer with
// nonzero size returns None.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_option_view_bytes perimortem_view_bytes_create(
    const U8* data,
    ABI_CONTRACT(Count, U64) size);

// Reads up to capacity bytes of a C string, excluding the first zero byte. Null and zero capacity
// produce the empty View. A string with no terminator within capacity uses the entire range.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_view_bytes perimortem_view_bytes_from_c_string(
    const char* source,
    ABI_CONTRACT(Count, U64) capacity);

C_LINKAGE EXPORTED(PERIMORTEM) const U8* perimortem_view_bytes_get_data(perimortem_view_bytes view);

C_LINKAGE EXPORTED(PERIMORTEM) ABI_CONTRACT(Count, U64)
    perimortem_view_bytes_get_size(perimortem_view_bytes view);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_view_bytes_is_empty(perimortem_view_bytes view);

// Indexing returns zero outside the range, so callers that need to distinguish a stored zero can
// check the index against the size.
C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_view_bytes_get(perimortem_view_bytes view, ABI_CONTRACT(Count, U64) index);

// A slice clamps `size` to the bytes available from `start`. A start outside the range returns the
// empty View.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_view_bytes perimortem_view_bytes_slice(
    perimortem_view_bytes view,
    ABI_CONTRACT(Count, U64) start,
    ABI_CONTRACT(Count, U64) size);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_view_bytes_equal(perimortem_view_bytes left, perimortem_view_bytes right);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_view_bytes_not_equal(perimortem_view_bytes left, perimortem_view_bytes right);

#endif
