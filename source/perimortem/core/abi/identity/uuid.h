// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_CORE_IDENTITY_UUID_H
#define PERIMORTEM_CORE_IDENTITY_UUID_H

#include "toolchain/toolchain.h"

// UUID records carry all 128 identifier bits in high and low U64 words. Each word uses the host's
// integer representation. Serialization defines how those bits are written as bytes or text for
// exchange between systems.
typedef struct perimortem_uuid {
  U64 high;
  U64 low;
} perimortem_uuid;

C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_uuid perimortem_uuid_create(U64 high, U64 low);

C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_uuid perimortem_uuid_get_value(perimortem_uuid uuid);

// Reports whether either word contains a nonzero bit.
C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_uuid_is_set(perimortem_uuid uuid);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_uuid_equal(perimortem_uuid left, perimortem_uuid right);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_uuid_not_equal(perimortem_uuid left, perimortem_uuid right);

// Compares `high` before `low` using unsigned order.
C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_uuid_less(perimortem_uuid left, perimortem_uuid right);

#endif
