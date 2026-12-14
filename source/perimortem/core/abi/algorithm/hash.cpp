// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/core/abi/algorithm/hash.h"

#include "perimortem/core/algorithm/hash.hpp"

using namespace Perimortem::Core;

auto perimortem_hash_bytes(perimortem_view_bytes source) -> U64 {
  const auto view = source.size == 0 ? View::Bytes() : View::Bytes(source.data[0], source.size);
  return Algorithm::Hash(view).get_value();
}

#define PERIMORTEM_DEFINE_HASH(type, suffix)         \
  auto perimortem_hash_##suffix(type value) -> U64 { \
    return Algorithm::Hash(value).get_value();       \
  }

PERIMORTEM_DEFINE_HASH(U8, u8)
PERIMORTEM_DEFINE_HASH(U16, u16)
PERIMORTEM_DEFINE_HASH(U32, u32)
PERIMORTEM_DEFINE_HASH(U64, u64)
PERIMORTEM_DEFINE_HASH(S8, s8)
PERIMORTEM_DEFINE_HASH(S16, s16)
PERIMORTEM_DEFINE_HASH(S32, s32)
PERIMORTEM_DEFINE_HASH(S64, s64)

#undef PERIMORTEM_DEFINE_HASH

auto perimortem_hash_count(U64 value) -> U64 {
  return Algorithm::Hash(Count(value)).get_value();
}

auto perimortem_hash_pointer(const void* value) -> U64 {
  return Algorithm::Hash(value).get_value();
}

auto perimortem_hash_rehash(U64 hash, U64 next) -> U64 {
  return Algorithm::Hash::rehash(hash, next);
}
