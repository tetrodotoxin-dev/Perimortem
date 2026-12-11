// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#define TOOLCHAIN_PRIVATE_HEADER 1

#include "perimortem/core/view/bytes.hpp"

namespace Perimortem::Compression::Zlib {
// Checks the wrapper header before a caller reserves decoded storage. Block contents are checked
// during inflation, which also checks the payload checksum when enabled.
auto validate_header(Core::View::Bytes source) -> Bool;

// Calculates the trailer checksum over the uncompressed payload. The encoder writes this value and
// the decoder compares it with the stored trailer.
auto calculate_checksum(Core::View::Bytes data) -> U32;

}  // namespace Perimortem::Compression::Zlib
