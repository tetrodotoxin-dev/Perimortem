// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/core/abi/algorithm/sort.h"

#include "perimortem/core/algorithm/sort.hpp"

using namespace Perimortem::Core;

#define PERIMORTEM_DEFINE_SORT(type, suffix)                              \
  auto perimortem_sort_##suffix(perimortem_access_vector_##suffix source) \
      -> perimortem_access_vector_##suffix {                              \
    const auto access = Access::Vector<type>(source.data, source.size);   \
    Algorithm::sort(access);                                              \
    return source;                                                        \
  }

PERIMORTEM_DEFINE_SORT(U8, u8)
PERIMORTEM_DEFINE_SORT(U16, u16)
PERIMORTEM_DEFINE_SORT(U32, u32)
PERIMORTEM_DEFINE_SORT(U64, u64)
PERIMORTEM_DEFINE_SORT(S8, s8)
PERIMORTEM_DEFINE_SORT(S16, s16)
PERIMORTEM_DEFINE_SORT(S32, s32)
PERIMORTEM_DEFINE_SORT(S64, s64)
PERIMORTEM_DEFINE_SORT(R32, r32)
PERIMORTEM_DEFINE_SORT(R64, r64)
PERIMORTEM_DEFINE_SORT(U64, count)

#undef PERIMORTEM_DEFINE_SORT
