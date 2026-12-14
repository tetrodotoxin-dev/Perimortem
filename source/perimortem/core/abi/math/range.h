// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_CORE_MATH_RANGE_H
#define PERIMORTEM_CORE_MATH_RANGE_H

#include "perimortem/core/abi/storage/option.h"

// Range describes consecutive indices from start up to, but excluding, start plus size. The end
// must fit Count. Empty ranges overlap no other range.
typedef struct perimortem_range {
  ABI_CONTRACT(Count, U64) start;
  ABI_CONTRACT(Count, U64) size;
} perimortem_range;

C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_option_count perimortem_range_try_end(perimortem_range range);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_range_is_empty(perimortem_range range);
C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_range_is_valid(perimortem_range range);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_range_has_overlap(perimortem_range left, perimortem_range right);

// Expands a valid range to include index. Returns zero and leaves the range unchanged if its
// exclusive end cannot fit Count or the previous range is invalid.
C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_range_include(perimortem_range* range, ABI_CONTRACT(Count, U64) index);

#endif
