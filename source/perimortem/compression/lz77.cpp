// # Tetrodotoxin
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/compression/lz77.hpp"

#ifdef __AVX2__
#include <immintrin.h>
#endif

#include "perimortem/core/data.hpp"
#include "perimortem/core/math/scalar.hpp"
#include "perimortem/core/storage/bytes.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Compression;

// `hash_table` maps a three byte hash to the most recent input position that
// produced it. `chain_table` maps each window position to the previous input
// position with the same hash, forming a linked list of match candidates.
// Together they implement a classic LZ77 sliding window hash chain.
constexpr Count hash_size = 32768;
constexpr Count window_size = 32768;
constexpr Count window_mask = window_size - 1;
constexpr U32 null_entry = 0xFFFFFFFF;

constexpr auto compute_hash(Storage::Bytes<3> data) -> Count {
  // Multiplication by the Knuth constant mixes all 24 source bits into the
  // upper 15 bits used to select one of the 32768 hash slots.
  constexpr U32 knuth_multiplier = 2654435761;
  U32 v = (U32(data[0]) << 16) | (U32(data[1]) << 8) | U32(data[2]);
  return Count((v * knuth_multiplier) >> 17);
}

// Returns the common prefix length at `position` and the earlier `candidate`,
// capped by `scan_limit`. The ranges may overlap because matching reads the
// immutable source rather than copying previously produced output.
constexpr auto extend_match(
    const U8* data,
    Count position,
    Count candidate,
    Count scan_limit) -> Count {
  Count match_length = 0;

#ifdef __AVX2__

  // Two AVX2 comparisons fill one 64 bit mismatch mask. Further unrolling hurt
  // short matches in local benchmarks, so each iteration scans 64 bytes.
  constexpr auto fused_channels = 2;
  constexpr auto avx2_channel_width = sizeof(__m256i);
  constexpr auto full_channel_width = avx2_channel_width * fused_channels;
  while (match_length + full_channel_width <= scan_limit) {
    const auto lower_source_chunk = _mm256_loadu_si256(
        Data::cast<const __m256i_u>(data + position + match_length));
    const auto lower_candidate_chunk = _mm256_loadu_si256(
        Data::cast<const __m256i_u>(data + candidate + match_length));

    const auto upper_source_chunk = _mm256_loadu_si256(
        Data::cast<const __m256i_u>(
            data + position + match_length + avx2_channel_width));
    const auto upper_candidate_chunk = _mm256_loadu_si256(
        Data::cast<const __m256i_u>(
            data + candidate + match_length + avx2_channel_width));

    // Invert and join the equality masks in byte order. The least set bit lets
    // `__builtin_ctzll` locate the first mismatch across both AVX2 registers.
    const U64 mismatch_mask = ~U64(_mm256_movemask_epi8(_mm256_cmpeq_epi8(
                                  lower_source_chunk, lower_candidate_chunk))) |
                              (~U64(_mm256_movemask_epi8(_mm256_cmpeq_epi8(
                                   upper_source_chunk, upper_candidate_chunk)))
                               << 32);

    if (mismatch_mask != 0) {
      match_length += Count(__builtin_ctzll(mismatch_mask));
      return match_length;
    }

    match_length += full_channel_width;
  }

#endif

  // Word comparisons also provide the main scan on targets without AVX2.
  // Copies allow arbitrary byte positions without requiring aligned pointers.
  constexpr Count word_size = Count(sizeof(U64));
  while (match_length + word_size <= scan_limit) {
    U64 source_chunk;
    U64 candidate_chunk;
    Data::copy(
        Data::cast<U8>(&source_chunk), data + position + match_length,
        word_size);
    Data::copy(
        Data::cast<U8>(&candidate_chunk), data + candidate + match_length,
        word_size);
    if (source_chunk != candidate_chunk) {
      match_length +=
          Count(__builtin_ctzll(source_chunk ^ candidate_chunk)) / 8;
      return match_length;
    }

    match_length += word_size;
  }

  while (match_length < scan_limit &&
         data[position + match_length] == data[candidate + match_length]) {
    match_length++;
  }

  return match_length;
}

Lz77::Lz77() {
  hash_table.forgetful_resize(hash_size);
  chain_table.forgetful_resize(window_size);
  reset();
}

auto Lz77::reset() -> void {
  Data::set(
      Data::cast<U8>(hash_table.get_access().get_data()), U8(0xFF),
      hash_size * sizeof(U32));
  Data::set(
      Data::cast<U8>(chain_table.get_access().get_data()), U8(0xFF),
      window_size * sizeof(U32));
}

auto Lz77::insert(View::Bytes source, Count position) -> void {
  if (source.get_size() - position < min_match) {
    return;
  }

  const Count hash =
      compute_hash(Storage::Bytes<3>(source.get_data() + position));
  chain_table.get_access().get_data()[position & window_mask] =
      hash_table.get_access().get_data()[hash];
  hash_table.get_access().get_data()[hash] = U32(position);
}

auto Lz77::find_match_and_insert(
    View::Bytes source,
    Count position,
    Count depth) -> Match {
  const U8* data = source.get_data();
  const Count remaining = source.get_size() - position;

  // Fewer than `min_match` bytes means we can't form a valid LZ77 match token.
  if (remaining < min_match) {
    return Match();
  }

  // Insert position before searching so future calls can find it but start the
  // search at the old chain head so we never match position against itself.
  const Count hash = compute_hash(Storage::Bytes<3>(data + position));
  U32 candidate = hash_table.get_access().get_data()[hash];
  chain_table.get_access().get_data()[position & window_mask] = candidate;
  hash_table.get_access().get_data()[hash] = U32(position);

  Count best_length = min_match - 1;
  Count best_distance = 0;
  const Count scan_limit = Math::Scalar::min(max_match, remaining);
  for (Count i = 0; i < depth && candidate != null_entry; i++) {
    const Count distance = position - candidate;
    if (distance > window_size) {
      break;
    }

    Count match_length =
        extend_match(data, position, Count(candidate), scan_limit);
    if (match_length > best_length) {
      best_length = match_length;
      best_distance = distance;
      if (best_length == max_match) {
        break;
      }
    }

    // Follow the hash chain to the preceding input position with the same hash.
    // Candidates are tested from newest to oldest until `depth` is exhausted.
    candidate = chain_table.get_access().get_data()[candidate & window_mask];
  }

  if (best_distance == 0) {
    return Match();
  }

  return Match(best_length, best_distance);
}

auto Lz77::find_match(View::Bytes source, Count position, Count depth) const
    -> Match {
  const U8* data = source.get_data();
  const Count remaining = source.get_size() - position;

  // Fewer than `min_match` bytes cannot form an LZ77 match token.
  if (remaining < min_match) {
    return Match();
  }

  const Count hash = compute_hash(Storage::Bytes<3>(data + position));
  Count best_length = min_match - 1;
  Count best_distance = 0;
  U32 candidate = hash_table.get_view().get_data()[hash];
  const Count scan_limit = Math::Scalar::min(max_match, remaining);
  for (Count i = 0; i < depth && candidate != null_entry; i++) {
    const Count distance = position - candidate;
    if (distance > window_size) {
      break;
    }

    const Count match_length =
        extend_match(data, position, Count(candidate), scan_limit);
    if (match_length > best_length) {
      best_length = match_length;
      best_distance = distance;

      // No later candidate can exceed `max_match`, so stop walking the chain
      // once that length is reached.
      if (best_length == max_match) {
        break;
      }
    }

    candidate = chain_table.get_view().get_data()[candidate & window_mask];
  }

  if (best_distance == 0) {
    return Match();
  }

  return Match(best_length, best_distance);
}
