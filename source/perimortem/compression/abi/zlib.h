// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_COMPRESSION_ZLIB_H
#define PERIMORTEM_COMPRESSION_ZLIB_H

#include "perimortem/core/abi/access/bytes.h"

enum perimortem_deflate_level {
  PERIMORTEM_DEFLATE_NONE,
  PERIMORTEM_DEFLATE_DEFAULT,
  PERIMORTEM_DEFLATE_BEST,
};

// Returns enough space for a zlib stream made from stored blocks. Returns None if the bound exceeds
// the range of Count.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_option_count perimortem_deflate_get_bound(ABI_CONTRACT(Count, U64) source_size);

// Writes a zlib stream into the supplied destination and returns the number of bytes written. Keep
// the source and destination disjoint. A null source address is accepted for an empty source. The
// destination always requires an address. Failure can leave partial output.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_option_count
    perimortem_deflate(perimortem_view_bytes source, perimortem_access_bytes destination, U8 level);

// Decodes a zlib stream into the supplied destination and returns the number of bytes written. Keep
// the source and destination disjoint. Supply a destination address even for zero capacity. Pass
// zero to skip the Adler32 payload check. Failure can leave partial output.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_option_count perimortem_inflate(
    perimortem_view_bytes source,
    perimortem_access_bytes destination,
    U8 checksum_required);

#endif
