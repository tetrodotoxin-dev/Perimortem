// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/core/algorithm/search.hpp"

#include "perimortem/core/data.hpp"
#include "perimortem/core/storage/bytes.hpp"

using namespace Perimortem::Core;

#ifdef __AVX2__

#include <immintrin.h>

#endif

auto Algorithm::Search::match(View::Bytes src, View::Bytes value) -> Storage::Option<Count> {
  const Count source_size = src.get_size();
  const Count value_size = value.get_size();
  if (value_size == 0) {
    return Count(0);
  }

  // A one byte query uses the dedicated byte scan without substring tail filtering or candidate
  // verification.
  if (value_size == 1) {
    return match(src, value[0]);
  }

  if (value_size > source_size) {
    return {};
  }

  const U8* source = src.get_data();
  const U8* query = value.get_data();
  if (value_size == source_size) {
    if (Data::compare(source, query, value_size)) {
      return Count(0);
    }

    return {};
  }

  Count i = 0;
  const Count tail_offset = value_size - 1;
  const U8 first = query[0];
  const U8 last = query[tail_offset];

#ifdef __AVX2__

  // Verification at the last candidate starts 31 bytes into the block and reads 32 bytes.
  constexpr Count width = sizeof(__m256i);
  constexpr Count required = 2 * width - 1;
  if (source_size >= required && value_size <= width) [[likely]] {
    Storage::Bytes<width> value_bytes = value;
    Storage::Bytes<width> value_filter;
    Data::set(value_filter.get_access().get_data(), 0xFF, value_size);

    const auto first_byte = _mm256_set1_epi8(first);
    const auto last_byte = _mm256_set1_epi8(last);
    const auto test_value =
        _mm256_loadu_si256(Data::cast<const __m256i_u>(value_bytes.get_view().get_data()));
    const auto test_filter =
        _mm256_loadu_si256(Data::cast<const __m256i_u>(value_filter.get_access().get_data()));

    // Compare the first and last query bytes at 32 candidate offsets. Only offsets matching both
    // endpoints load and compare the complete query.
    for (; i <= source_size - required; i += width) {
      const auto head_block = _mm256_loadu_si256(Data::cast<const __m256i_u>(source + i));
      const auto tail_block =
          _mm256_loadu_si256(Data::cast<const __m256i_u>(source + i + tail_offset));

      const auto head_slots = _mm256_cmpeq_epi8(head_block, first_byte);
      const auto tail_slots = _mm256_cmpeq_epi8(tail_block, last_byte);
      const auto test_ranges = _mm256_and_si256(head_slots, tail_slots);
      auto range_mask = U32(_mm256_movemask_epi8(test_ranges));
      while (range_mask) {
        const Count index = __builtin_ctzg(range_mask);
        range_mask &= range_mask - 1;

        // Zero bytes beyond the target length before comparing the complete register. One vector
        // comparison can then validate the candidate without constructing a separate short range.
        const auto test_block = _mm256_loadu_si256(Data::cast<const __m256i_u>(source + i + index));
        const auto possible_match = _mm256_and_si256(test_block, test_filter);
        const auto match_value = _mm256_cmpeq_epi8(possible_match, test_value);
        auto match = U32(_mm256_movemask_epi8(match_value));
        if (match == 0xFFFFFFFF) {
          return i + index;
        }
      }
    }
  }

#endif

  // The same scan handles the vector tail and targets without AVX2.
  for (; i < source_size - tail_offset; i++) {
    // Skip unless both head and tail bytes match. Any mismatch rules out this position without
    // touching the middle bytes.
    if (source[i] != first || source[i + tail_offset] != last) {
      continue;
    }

    if (Data::compare(source + i + 1, query + 1, value_size - 2)) {
      return i;
    }
  }

  return {};
}

auto Algorithm::Search::match(View::Bytes src, U8 value) -> Storage::Option<Count> {
  // Byte queries need one equality mask per block and no separate candidate verification.
  const Count source_size = src.get_size();
  const U8* source_data = src.get_data();
  Count i = 0;

#ifdef __AVX2__

  constexpr Count width = sizeof(__m256i);
  if (source_size >= width) [[likely]] {
    const auto test_mask = _mm256_set1_epi8(value);

    // Each comparison covers 32 consecutive bytes. The least set mask bit gives the first matching
    // offset and preserves first occurrence behavior.
    for (; i <= source_size - width; i += width) {
      const auto source_block = _mm256_loadu_si256(Data::cast<const __m256i_u>(source_data + i));

      const auto source_hits = _mm256_cmpeq_epi8(source_block, test_mask);
      const auto range_mask = U32(_mm256_movemask_epi8(source_hits));
      if (range_mask) {
        const Count index = __builtin_ctzg(range_mask);
        return i + index;
      }
    }
  }

#endif

  // Scan bytes not covered by the vector loop. This is also the complete path on targets without
  // AVX2.
  for (; i < source_size; i++) {
    if (value == source_data[i]) {
      return i;
    }
  }

  return {};
}
