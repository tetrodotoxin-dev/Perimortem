// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_CORE_ALGORITHM_SEARCH_H
#define PERIMORTEM_CORE_ALGORITHM_SEARCH_H

#include "perimortem/core/abi/storage/option.h"
#include "perimortem/core/abi/view/bytes.h"
#include "perimortem/core/abi/view/vector.h"

// Search returns the first matching byte offset in `source`. An absent match returns None. An empty
// byte sequence matches at offset zero.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_option_count perimortem_search_match_bytes(
    perimortem_view_bytes source,
    perimortem_view_bytes query);

C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_option_count perimortem_search_match_byte(perimortem_view_bytes source, U8 query);

// Match returns the first equal element's index or None when no element matches. Minimum and
// maximum return None for empty vectors and keep the first index on ties. A real comparison
// involving NaN leaves the current minimum or maximum unchanged.
#define PERIMORTEM_DECLARE_VECTOR_SEARCH(type, suffix)                                            \
  C_LINKAGE EXPORTED(PERIMORTEM)                                                                  \
  perimortem_option_count perimortem_search_match_##suffix(                                       \
      perimortem_view_vector_##suffix source, type query);                                        \
  C_LINKAGE EXPORTED(PERIMORTEM)                                                                  \
  perimortem_option_count perimortem_search_min_##suffix(perimortem_view_vector_##suffix source); \
  C_LINKAGE EXPORTED(PERIMORTEM)                                                                  \
  perimortem_option_count perimortem_search_max_##suffix(perimortem_view_vector_##suffix source);

PERIMORTEM_DECLARE_VECTOR_SEARCH(U8, u8)
PERIMORTEM_DECLARE_VECTOR_SEARCH(U16, u16)
PERIMORTEM_DECLARE_VECTOR_SEARCH(U32, u32)
PERIMORTEM_DECLARE_VECTOR_SEARCH(U64, u64)
PERIMORTEM_DECLARE_VECTOR_SEARCH(S8, s8)
PERIMORTEM_DECLARE_VECTOR_SEARCH(S16, s16)
PERIMORTEM_DECLARE_VECTOR_SEARCH(S32, s32)
PERIMORTEM_DECLARE_VECTOR_SEARCH(S64, s64)
PERIMORTEM_DECLARE_VECTOR_SEARCH(R32, r32)
PERIMORTEM_DECLARE_VECTOR_SEARCH(R64, r64)
PERIMORTEM_DECLARE_VECTOR_SEARCH(ABI_CONTRACT(Count, U64), count)

#undef PERIMORTEM_DECLARE_VECTOR_SEARCH

typedef U8 (*perimortem_search_evaluation)(void* context, void* handle);

// Visits handles in source order and returns the index of the first nonzero callback result. The
// caller provides a present View and keeps its storage and callback context valid through the call.
// Each handle is passed through unchanged, including null handles. An empty View, a null callback
// or a scan without a match returns None.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_option_count perimortem_search_candidate(
    perimortem_view_vector_handle source,
    perimortem_search_evaluation evaluation,
    void* context);

#endif
