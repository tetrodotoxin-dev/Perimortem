// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/core/abi/algorithm/search.h"

#include "perimortem/core/algorithm/search.hpp"

using namespace Perimortem::Core;

static constexpr auto from_abi(perimortem_view_bytes bytes) -> View::Bytes {
  if (bytes.size == 0) {
    return View::Bytes();
  }

  return View::Bytes(bytes.data[0], bytes.size);
}

static constexpr auto to_abi(Storage::Option<Count> match) -> perimortem_option_count {
  const auto found = [](Count index) -> perimortem_option_count { return index; };

  const auto missing = [] { return PERIMORTEM_OPTION_COUNT_NONE; };

  return match.visit(found, missing);
}

auto perimortem_search_match_bytes(perimortem_view_bytes source, perimortem_view_bytes query)
    -> perimortem_option_count {
  return to_abi(Algorithm::Search::match(from_abi(source), from_abi(query)));
}

auto perimortem_search_match_byte(perimortem_view_bytes source, U8 query)
    -> perimortem_option_count {
  return to_abi(Algorithm::Search::match(from_abi(source), query));
}

template <typename element_type>
static constexpr auto from_abi(const element_type* data, Count size) -> View::Vector<element_type> {
  if (size == 0) {
    return View::Vector<element_type>();
  }

  return View::Vector<element_type>(data[0], size);
}

#define PERIMORTEM_DEFINE_VECTOR_SEARCH(type, suffix)                                       \
  auto perimortem_search_match_##suffix(perimortem_view_vector_##suffix source, type query) \
      -> perimortem_option_count {                                                          \
    return to_abi(Algorithm::Search::match(from_abi(source.data, source.size), query));     \
  }                                                                                         \
  auto perimortem_search_min_##suffix(perimortem_view_vector_##suffix source)               \
      -> perimortem_option_count {                                                          \
    return to_abi(Algorithm::Search::min(from_abi(source.data, source.size)));              \
  }                                                                                         \
  auto perimortem_search_max_##suffix(perimortem_view_vector_##suffix source)               \
      -> perimortem_option_count {                                                          \
    return to_abi(Algorithm::Search::max(from_abi(source.data, source.size)));              \
  }

PERIMORTEM_DEFINE_VECTOR_SEARCH(U8, u8)
PERIMORTEM_DEFINE_VECTOR_SEARCH(U16, u16)
PERIMORTEM_DEFINE_VECTOR_SEARCH(U32, u32)
PERIMORTEM_DEFINE_VECTOR_SEARCH(U64, u64)
PERIMORTEM_DEFINE_VECTOR_SEARCH(S8, s8)
PERIMORTEM_DEFINE_VECTOR_SEARCH(S16, s16)
PERIMORTEM_DEFINE_VECTOR_SEARCH(S32, s32)
PERIMORTEM_DEFINE_VECTOR_SEARCH(S64, s64)
PERIMORTEM_DEFINE_VECTOR_SEARCH(R32, r32)
PERIMORTEM_DEFINE_VECTOR_SEARCH(R64, r64)
PERIMORTEM_DEFINE_VECTOR_SEARCH(U64, count)

#undef PERIMORTEM_DEFINE_VECTOR_SEARCH

auto perimortem_search_candidate(
    perimortem_view_vector_handle source,
    perimortem_search_evaluation evaluation,
    void* context) -> perimortem_option_count {
  if (!evaluation) {
    return PERIMORTEM_OPTION_COUNT_NONE;
  }

  const auto evaluate = [&](void* handle) { return Bool(evaluation(context, handle) != 0); };

  return to_abi(Algorithm::Search::candidate(from_abi(source.data, source.size), evaluate));
}
