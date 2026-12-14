// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_CORE_ALGORITHM_SORT_H
#define PERIMORTEM_CORE_ALGORITHM_SORT_H

#include "perimortem/core/abi/access/vector.h"

// Sort orders a writable Vector in ascending order and returns access to the same storage. Equal
// elements may change order. Real vectors must be free of NaN values.
#define PERIMORTEM_DECLARE_SORT(suffix)                                                      \
  C_LINKAGE EXPORTED(PERIMORTEM) perimortem_access_vector_##suffix perimortem_sort_##suffix( \
      perimortem_access_vector_##suffix source);

PERIMORTEM_DECLARE_SORT(u8)
PERIMORTEM_DECLARE_SORT(u16)
PERIMORTEM_DECLARE_SORT(u32)
PERIMORTEM_DECLARE_SORT(u64)
PERIMORTEM_DECLARE_SORT(s8)
PERIMORTEM_DECLARE_SORT(s16)
PERIMORTEM_DECLARE_SORT(s32)
PERIMORTEM_DECLARE_SORT(s64)
PERIMORTEM_DECLARE_SORT(r32)
PERIMORTEM_DECLARE_SORT(r64)
PERIMORTEM_DECLARE_SORT(count)

#undef PERIMORTEM_DECLARE_SORT

#endif
