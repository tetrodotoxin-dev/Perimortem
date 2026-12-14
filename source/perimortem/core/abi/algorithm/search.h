// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_CORE_ALGORITHM_SEARCH_H
#define PERIMORTEM_CORE_ALGORITHM_SEARCH_H

#include "perimortem/core/abi/storage/option.h"
#include "perimortem/core/abi/view/bytes.h"

// Search returns the first matching byte offset in `source`. An absent match returns None. An empty
// byte sequence matches at offset zero.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_option_count perimortem_search_match_bytes(
    perimortem_view_bytes source,
    perimortem_view_bytes query);

C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_option_count perimortem_search_match_byte(perimortem_view_bytes source, U8 query);

#endif
