// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_SERIALIZATION_ENCODINGS_BASE64_H
#define PERIMORTEM_SERIALIZATION_ENCODINGS_BASE64_H

#include "perimortem/core/abi/view/bytes.h"
#include "perimortem/memory/abi/allocator/arena.h"

// Encodes bytes as canonical padded Base64. The result remains valid until the Arena is reset or
// destroyed. Empty input succeeds without allocating. A missing Arena, absent source or output
// length outside the range of Count returns None.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_option_view_bytes perimortem_base64_encode(
    perimortem_arena* arena,
    perimortem_view_bytes source);

// Decodes canonical padded Base64 into the Arena with the same View lifetime as encode. Malformed
// input returns None before allocating. Empty input succeeds without allocating.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_option_view_bytes perimortem_base64_decode(
    perimortem_arena* arena,
    perimortem_view_bytes source);

#endif
