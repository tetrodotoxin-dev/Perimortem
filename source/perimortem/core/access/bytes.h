// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_CORE_ACCESS_BYTES_H
#define PERIMORTEM_CORE_ACCESS_BYTES_H

#include "toolchain/toolchain.h"

// The ABI represents writable bytes with one pointer and byte count. A null
// pointer denotes an empty range and producers pair it with a zero count.
// Nonempty ranges require writable storage for the complete byte count.
// Relocating or releasing that storage invalidates every copied record.
typedef struct perimortem_access_bytes {
  U8* data;
  Count size;
} perimortem_access_bytes;

#endif
