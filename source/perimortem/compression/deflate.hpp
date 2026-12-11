// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/access/bytes.hpp"
#include "perimortem/core/storage/option.hpp"

namespace Perimortem::Compression {
// Deflate compresses bytes into a zlib stream in caller supplied storage.
// Stored blocks let callers reserve a known maximum before compression begins.
class Deflate {
 public:
  // None writes stored blocks without LZ77 or Huffman coding. Default examines
  // up to eight hash chain candidates for each match. Best examines up to 128,
  // spending more compression time to search for longer matches.
  enum class Level : U8 {
    None = 0,
    Default = 1,
    Best = 2,
  };

  // Returns the bytes needed to encode `source_size` bytes as stored blocks,
  // including the zlib wrapper. Overflow returns None.
  static EXPORTED(PERIMORTEM) auto get_bound(Count source_size) -> Core::Storage::Option<Count>;

  // Returns the number of bytes written. A destination of `get_bound` bytes
  // fits even when compression falls back to stored blocks. Insufficient space
  // returns None and may leave bytes in the destination. Source and destination
  // must be disjoint. Higher levels use temporary storage for the match search.
  // The match search stores positions as U32. Inputs of 4 GB or more use stored
  // blocks, as do inputs whose worst case token array would exceed one allocator block.
  static EXPORTED(PERIMORTEM) auto deflate(
      Core::View::Bytes source,
      Core::Access::Bytes destination,
      Level level = Level::Default) -> Core::Storage::Option<Count>;
};

}  // namespace Perimortem::Compression
