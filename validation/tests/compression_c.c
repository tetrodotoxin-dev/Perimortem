// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "validation/tests/compression_c.h"

#include "perimortem/compression/abi/zlib.h"

U32 perimortem_validation_compression(void) {
  const U8 raw[] = {0x42};

  const U8 fixed[] = {0x78, 0xDA, 0x73, 0x02, 0x00, 0x00, 0x43, 0x00, 0x43};

  const perimortem_view_bytes known_stream = {fixed, sizeof(fixed)};

  const perimortem_view_bytes source = {raw, sizeof(raw)};

  U8 encoded[32] = {0};

  U8 decoded[2] = {0, 0xFF};

  const perimortem_access_bytes output = {decoded, sizeof(raw)};

  const perimortem_option_count fixed_size = perimortem_inflate(known_stream, output, 1);
  if (fixed_size != sizeof(raw) || decoded[0] != raw[0] || decoded[1] != 0xFF) {
    return __LINE__;
  }

  const perimortem_option_count bound = perimortem_deflate_get_bound(sizeof(raw));
  if (bound != 12) {
    return __LINE__;
  }

  const perimortem_access_bytes compressed = {encoded, bound};

  const perimortem_option_count written =
      perimortem_deflate(source, compressed, PERIMORTEM_DEFLATE_NONE);
  if (written != bound) {
    return __LINE__;
  }

  const perimortem_view_bytes stream = {encoded, written};

  const perimortem_access_bytes no_space = {decoded, 0};

  encoded[written - 1] ^= 1;
  decoded[0] = 0;

  const perimortem_option_count bad_checksum = perimortem_inflate(stream, output, 1);
  const perimortem_option_count unchecked = perimortem_inflate(stream, output, 0);
  const perimortem_option_count too_small = perimortem_inflate(stream, no_space, 0);
  if (bad_checksum != PERIMORTEM_OPTION_COUNT_NONE || unchecked != sizeof(raw) ||
      too_small != PERIMORTEM_OPTION_COUNT_NONE || decoded[0] != raw[0] || decoded[1] != 0xFF) {
    return __LINE__;
  }

  const perimortem_view_bytes empty = {0};

  const perimortem_access_bytes capacity = {encoded, sizeof(encoded)};

  const perimortem_option_count empty_size =
      perimortem_deflate(empty, capacity, PERIMORTEM_DEFLATE_DEFAULT);
  if (empty_size == PERIMORTEM_OPTION_COUNT_NONE) {
    return __LINE__;
  }

  const perimortem_view_bytes empty_stream = {encoded, empty_size};

  const perimortem_option_count zero = perimortem_inflate(empty_stream, no_space, 1);
  if (zero != 0) {
    return __LINE__;
  }

  const perimortem_view_bytes invalid = {0, 1};

  const perimortem_access_bytes oversized = {decoded, (U64)1 << 63};

  const perimortem_option_count invalid_source =
      perimortem_deflate(invalid, capacity, PERIMORTEM_DEFLATE_DEFAULT);
  const perimortem_option_count invalid_destination =
      perimortem_inflate(known_stream, oversized, 1);
  const perimortem_option_count overflow = perimortem_deflate_get_bound(((U64)1 << 63) - 1);
  if (invalid_source != PERIMORTEM_OPTION_COUNT_NONE ||
      invalid_destination != PERIMORTEM_OPTION_COUNT_NONE ||
      overflow != PERIMORTEM_OPTION_COUNT_NONE) {
    return __LINE__;
  }

  return 0;
}
