// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_CORE_STORAGE_OPTION_H
#define PERIMORTEM_CORE_STORAGE_OPTION_H

#include "toolchain/toolchain.h"

// Optional counts use one U64. All bits set represents None. Present counts use the range [0,
// 2^63), which includes zero.
typedef U64 perimortem_option_count;

#define PERIMORTEM_OPTION_COUNT_NONE (~(U64)0)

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
