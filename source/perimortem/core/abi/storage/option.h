// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_CORE_STORAGE_OPTION_H
#define PERIMORTEM_CORE_STORAGE_OPTION_H

#include "toolchain/toolchain.h"

// Optional counts use one U64. All bits set represents None. Present counts use the range [0,
// 2^63), which includes zero.
typedef U64 perimortem_option_count;

#define PERIMORTEM_OPTION_COUNT_NONE (~(U64)0)

// Scalar options retain every value of their payload type. A nonzero presence flag selects the
// payload. A zero initialized record represents None.
#define PERIMORTEM_DECLARE_SCALAR_OPTION(type, record) \
  typedef struct record {                              \
    type value;                                        \
    U8 present;                                        \
  } record

PERIMORTEM_DECLARE_SCALAR_OPTION(U8, perimortem_option_u8);
PERIMORTEM_DECLARE_SCALAR_OPTION(U16, perimortem_option_u16);
PERIMORTEM_DECLARE_SCALAR_OPTION(U32, perimortem_option_u32);
PERIMORTEM_DECLARE_SCALAR_OPTION(U64, perimortem_option_u64);
PERIMORTEM_DECLARE_SCALAR_OPTION(S8, perimortem_option_s8);
PERIMORTEM_DECLARE_SCALAR_OPTION(S16, perimortem_option_s16);
PERIMORTEM_DECLARE_SCALAR_OPTION(S32, perimortem_option_s32);
PERIMORTEM_DECLARE_SCALAR_OPTION(S64, perimortem_option_s64);
PERIMORTEM_DECLARE_SCALAR_OPTION(R32, perimortem_option_r32);
PERIMORTEM_DECLARE_SCALAR_OPTION(R64, perimortem_option_r64);

#undef PERIMORTEM_DECLARE_SCALAR_OPTION

// The address signals presence. A nonnull address with zero size is a present empty range. None has
// a null address and producers set its size to zero. Read the range only when present.
typedef struct perimortem_option_view_bytes {
  const U8* data;
  ABI_CONTRACT(Count, U64) size;
} perimortem_option_view_bytes;

typedef struct perimortem_option_access_bytes {
  U8* data;
  ABI_CONTRACT(Count, U64) size;
} perimortem_option_access_bytes;

#endif
