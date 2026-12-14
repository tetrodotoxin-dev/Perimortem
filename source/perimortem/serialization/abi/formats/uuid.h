// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_SERIALIZATION_FORMATS_UUID_H
#define PERIMORTEM_SERIALIZATION_FORMATS_UUID_H

#include "perimortem/core/abi/access/bytes.h"
#include "perimortem/core/abi/identity/uuid.h"

// The arrays hold the complete UUID text without a null terminator.
typedef struct perimortem_compact_uuid_string {
  U8 data[32];
} perimortem_compact_uuid_string;

typedef struct perimortem_hyphenated_uuid_string {
  U8 data[36];
} perimortem_hyphenated_uuid_string;

// Reports whether source contains exactly 32 packed or 36 dashed hexadecimal bytes.
C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_uuid_text_is_valid(perimortem_view_bytes source);

// Reads either letter case. Returns one and writes the UUID on success, including the zero UUID.
// Failure leaves the caller's result unchanged.
C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_uuid_deserialize(perimortem_view_bytes source, perimortem_uuid* result);

// Parses a compact UUID. The result is written only when all digits are valid.
C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_uuid_deserialize_compact(
    const perimortem_compact_uuid_string* source,
    perimortem_uuid* result);

// Parses a UUID with hyphens. Success requires valid digits and all four separators.
C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_uuid_deserialize_hyphenated(
    const perimortem_hyphenated_uuid_string* source,
    perimortem_uuid* result);

// Writes 36 lowercase dashed bytes without a terminator. Returns a View over those bytes or None
// when the destination is too short. Failure leaves the destination unchanged.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_option_view_bytes perimortem_uuid_serialize(
    perimortem_uuid source,
    perimortem_access_bytes destination);

// Returns 36 lowercase bytes with all four separators.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_hyphenated_uuid_string perimortem_uuid_serialize_hyphenated(perimortem_uuid source);

#endif
