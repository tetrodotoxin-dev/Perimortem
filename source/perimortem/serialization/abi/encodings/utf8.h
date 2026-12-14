// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_SERIALIZATION_ENCODINGS_UTF8_H
#define PERIMORTEM_SERIALIZATION_ENCODINGS_UTF8_H

#include "perimortem/core/abi/storage/result.h"
#include "perimortem/core/abi/view/bytes.h"
#include "perimortem/core/abi/view/vector.h"
#include "perimortem/memory/abi/allocator/arena.h"

// Validates a UTF-8 byte range and returns a View over the same bytes. Empty input succeeds. A
// malformed sequence or absent source returns None. The validated bytes must remain unchanged.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_option_view_bytes perimortem_utf8_decode(perimortem_view_bytes source);

// Counts Unicode scalar values in valid UTF-8. A malformed sequence or absent source returns None.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_option_count perimortem_utf8_get_size(perimortem_view_bytes source);

// Converts UTF-8 to host-order U16 values in the Arena. Nonempty results have a zero after the
// View. Empty input returns the empty Vector View. A missing Arena, absent source or malformed
// sequence returns the absent Vector View with a null pointer and size one.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_view_vector_u16 perimortem_utf8_to_utf16(
    perimortem_arena* arena,
    perimortem_view_bytes source);

// Measures the UTF-8 length of host-order UTF-16. An absent range or unpaired surrogate returns
// None. A present empty range measures zero.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_option_count perimortem_utf8_size(perimortem_view_vector_u16 source);

PERIMORTEM_DECLARE_RESULT(
    perimortem_utf8_result,
    perimortem_view_bytes,
    U8,
    PERIMORTEM_UTF8_VALUE = 0,
    PERIMORTEM_UTF8_ERROR = 1);

enum perimortem_utf8_failure {
  PERIMORTEM_UTF8_INVALID_UTF16,
  PERIMORTEM_UTF8_INSUFFICIENT_CAPACITY,
};

// Converts host-order UTF-16 into the supplied writable bytes. Source and destination must be
// disjoint. The returned View covers the written bytes without a terminator. Failure leaves the
// destination unchanged. A missing destination reports insufficient capacity. Empty input with a
// supplied destination produces the empty byte View.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_utf8_result perimortem_utf8_from_utf16(
    perimortem_view_vector_u16 source,
    perimortem_access_bytes destination);

#endif
