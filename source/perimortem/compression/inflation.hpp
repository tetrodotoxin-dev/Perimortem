// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/access/bytes.hpp"
#include "perimortem/core/storage/option.hpp"

namespace Perimortem::Compression {
// Inflation decodes a zlib stream into caller supplied storage. The destination bounds the decoded
// size, so decoding needs no allocation.
class Inflation {
 public:
  // Returns the number of bytes written, including zero for an empty stream. Source and destination
  // must be disjoint. Invalid input, insufficient space, or a failed checksum returns None. Failure
  // can leave bytes in the destination. Pass False for `checksum_required` to skip the Adler32
  // payload check.
  static EXPORTED(PERIMORTEM) auto inflate(
      Core::View::Bytes source,
      Core::Access::Bytes destination,
      Bool checksum_required = True) -> Core::Storage::Option<Count>;
};

}  // namespace Perimortem::Compression
