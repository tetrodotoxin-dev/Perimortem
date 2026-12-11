// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/compression/deflate.hpp"

#include "perimortem/compression/bit_stream/writer.hpp"
#include "perimortem/compression/codes.hpp"
#include "perimortem/compression/huffman.hpp"
#include "perimortem/compression/lz77.hpp"
#include "perimortem/compression/zlib.hpp"
#include "perimortem/core/data.hpp"
#include "perimortem/core/diagnostics/log.hpp"
#include "perimortem/core/diagnostics/message.hpp"
#include "perimortem/core/math/scalar.hpp"
#include "perimortem/core/storage/bytes.hpp"
#include "perimortem/core/storage/vector.hpp"
#include "perimortem/core/view/null_terminated.hpp"
#include "perimortem/memory/allocator/limits.hpp"
#include "perimortem/memory/thread/vector.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Compression;
using namespace Perimortem::Memory;

constexpr Count deflate_literal_len_count = 286;
constexpr Count deflate_distance_count = 30;

// DEFLATE represents a match length or distance as one alphabet symbol plus a
// variable width remainder. Keeping that symbol, width and remainder together
// lets the precomputed length table and distance conversion feed the bit writer
// without repeating code specific arithmetic.
class BackReferenceEncoding {
 public:
  constexpr BackReferenceEncoding() : symbol(0), extra_bits(0), extra_value(0) {}

  constexpr BackReferenceEncoding(Count symbol, U32 extra_value, Count extra_bits)
      : symbol(symbol), extra_bits(extra_bits), extra_value(extra_value) {}

  auto get_symbol() const -> Count { return symbol; }

  auto get_extra_value() const -> U32 { return extra_value; }

  auto get_extra_bits() const -> Count { return extra_bits; }

  // Builds a table indexed by match length minus `Lz77::min_match`. Runtime
  // encoding can then resolve every valid length from 3 through 258 with one
  // lookup instead of scanning the 29 length codes.
  static constexpr auto build_length_encoding_table()
      -> Storage::Vector<BackReferenceEncoding, 256> {
    constexpr Count length_symbol_offset = 257;
    Storage::Vector<BackReferenceEncoding, 256> table;
    for (Count i = Lz77::min_match; i <= Lz77::max_match; i++) {
      Count code = 0;
      for (Count j = Codes::length_base.get_size() - 1; j > 0; j--) {
        if (i >= Codes::length_base[j]) {
          code = j;
          break;
        }
      }

      table[i - Lz77::min_match] = BackReferenceEncoding(
          length_symbol_offset + code, U32(i - Codes::length_base[code]),
          Codes::length_extra_bits[code]);
    }

    return table;
  }

 private:
  Count symbol;
  Count extra_bits;
  U32 extra_value;
};

constexpr Storage::Vector<BackReferenceEncoding, 256> length_encoding_table =
    BackReferenceEncoding::build_length_encoding_table();

// A cached Lz77 output token which is either a literal byte or back reference.
// Caching the token stream lets deflate_dynamic run Lz77 once and build optimal
// Huffman codes from the cached frequencies before emitting.
//
// Match tokens store the distance encoding in advance so `emit_lz77_tokens`
// never calls encode_distance a second time.
class Token {
 public:
  Token() = default;
  Token(U8 literal_value)
      : length(0), extra_value(0), distance_symbol(0), extra_bits(0), literal(literal_value) {}

  Token(Count match_length, const BackReferenceEncoding& distance_encoding)
      : length(U16(match_length)),
        extra_value(U16(distance_encoding.get_extra_value())),
        distance_symbol(U8(distance_encoding.get_symbol())),
        extra_bits(U8(distance_encoding.get_extra_bits())),
        literal(0) {}

  auto is_match() const -> Bool { return length >= U16(Lz77::min_match); }

  auto get_length() const -> Count { return Count(length); }

  auto get_distance_symbol() const -> Count { return Count(distance_symbol); }

  auto get_extra_value() const -> U32 { return U32(extra_value); }

  auto get_extra_bits() const -> Count { return Count(extra_bits); }

  auto get_literal() const -> U8 { return literal; }

 private:
  U16 length;
  U16 extra_value;
  U8 distance_symbol;
  U8 extra_bits;
  U8 literal;
};

// RleEntry stores one symbol from a dynamic header's compressed code length
// sequence. Symbols zero through fifteen carry a length directly. Symbols
// sixteen through eighteen combine extra bits and a value to repeat the
// previous length or a run of zeros.
class RleEntry {
 public:
  RleEntry() : extra_value(0), symbol(0), extra_bits(0) {}

  RleEntry(U8 symbol, U8 extra_bits, U32 extra_value)
      : extra_value(extra_value), symbol(symbol), extra_bits(extra_bits) {}

  auto get_symbol() const -> U8 { return symbol; }

  auto get_extra_bits() const -> U8 { return extra_bits; }

  auto get_extra_value() const -> U32 { return extra_value; }

 private:
  U32 extra_value;
  U8 symbol;
  U8 extra_bits;
};

static constexpr Count zlib_header_size = 2;
static constexpr Count zlib_wrapper_size = zlib_header_size + sizeof(U32);
static constexpr Count stored_block_header_size = 5;
static constexpr Count max_stored_block_size = U16(-1);

// O(1) distance encoding through bit width arithmetic.
constexpr auto encode_distance(Count d) -> BackReferenceEncoding {
  if (d <= 2) {
    return BackReferenceEncoding(d - 1, 0, 0);
  }

  const Count msb = Count(31 - __builtin_clzg(U32(d - 1), 32));
  const Count code = 2 * msb + (((d - 1) >> (msb - 1)) & 1);
  const Count extra_bits = msb - 1;
  return BackReferenceEncoding(code, U32(d - Codes::distance_base[code]), extra_bits);
}

static auto finish_stream(View::Bytes source, Access::Bytes output, Count payload_size)
    -> Storage::Option<Count> {
  auto bytes = output.get_data();

  // These zlib flags select a 32 KB window and require no preset dictionary.
  bytes[0] = 0x78;
  bytes[1] = 0x9C;

  const U32 checksum = Zlib::calculate_checksum(source);
  Data::write<Data::ByteOrder::Big>(
      Data::cast<U32>(bytes + zlib_header_size + payload_size), checksum);
  return zlib_wrapper_size + payload_size;
}

constexpr auto rle_encode_code_lengths(
    View::Vector<U8> literal_len_lengths,
    View::Vector<U8> distance_lengths,
    Storage::Vector<RleEntry, 320>& output) -> Count {
  const Count literal_length_count = literal_len_lengths.get_size();
  const auto* literal_data = literal_len_lengths.get_data();
  const auto* distance_data = distance_lengths.get_data();
  auto lengths_at = [&](Count index) -> U8 {
    return index < literal_length_count ? literal_data[index]
                                        : distance_data[index - literal_length_count];
  };

  const Count total = literal_length_count + distance_lengths.get_size();
  Count count = 0;
  Count position = 0;
  while (position < total) {
    U8 length = lengths_at(position);
    if (length == 0) {
      Count run = 1;
      while (position + run < total && lengths_at(position + run) == 0 && run < 138) {
        run++;
      }

      if (run >= 11) {
        output[count++] = RleEntry(U8(18), U8(7), U32(run - 11));
      } else if (run >= 3) {
        output[count++] = RleEntry(U8(17), U8(3), U32(run - 3));
      } else {
        for (Count r = 0; r < run; r++) {
          output[count++] = RleEntry();
        }
      }

      position += run;
    } else {
      output[count++] = RleEntry(length, U8(0), U32(0));
      position++;

      Count run = 0;
      while (position + run < total && lengths_at(position + run) == length && run < 6) {
        run++;
      }

      if (run >= 3) {
        output[count++] = RleEntry(U8(16), U8(2), U32(run - 3));
        position += run;
      }
    }
  }

  return count;
}

constexpr auto write_dynamic_block_header(
    BitStream::Writer& writer,
    View::Vector<U8> literal_len_lengths,
    Count literal_index,
    View::Vector<U8> distance_lengths,
    Count distance_index) -> void {
  Storage::Vector<RleEntry, 320> rle;
  Count rle_count = rle_encode_code_lengths(
      View::Vector<U8>(literal_len_lengths.get_data()[0], literal_index + 257),
      View::Vector<U8>(distance_lengths.get_data()[0], distance_index + 1), rle);

  Storage::Vector<U32, Codes::code_length_order.get_size()> meta_freq;
  for (Count i = 0; i < Codes::code_length_order.get_size(); i++) {
    meta_freq[i] = 0;
  }

  for (Count i = 0; i < rle_count; i++) {
    meta_freq[rle[i].get_symbol()]++;
  }

  Storage::Vector<U8, Codes::code_length_order.get_size()> meta_lengths;

  // Each entry in this alphabet is serialized in three bits, so a length
  // above seven would lose its high bit and change the code at the decoder.
  constexpr Count max_meta_code_bits = 7;
  Huffman::compute_lengths(meta_freq.get_view(), meta_lengths.get_access(), max_meta_code_bits);

  // Trim trailing zero length entries from the meta table.
  // The minimum allowed is 4, so we stop at index 3.
  const Huffman meta_table(meta_lengths.get_view());
  Count code_length = Codes::code_length_order.get_size() - 1;
  while (code_length > 3 && meta_lengths[Codes::code_length_order[code_length]] == 0) {
    code_length--;
  }

  writer.write_bits(U32(literal_index), 5);
  writer.write_bits(U32(distance_index), 5);
  writer.write_bits(U32(code_length - 3), 4);
  for (Count i = 0; i <= code_length; i++) {
    writer.write_bits(meta_lengths[Codes::code_length_order[i]], 3);
  }

  for (Count i = 0; i < rle_count; i++) {
    auto meta_code = meta_table.encode_symbol(rle[i].get_symbol());
    writer.write_code(meta_code.get_code(), meta_code.get_length());
    writer.write_bits(rle[i].get_extra_value(), rle[i].get_extra_bits());
  }
}

static auto deflate_stored(View::Bytes source, Access::Bytes output, Count size)
    -> Storage::Option<Count> {
  if (size > output.get_size()) [[unlikely]] {
    return {};
  }

  auto bytes = output.get_data() + zlib_header_size;
  Count remaining = source.get_size();
  Count position = 0;
  do {
    const Count length = Math::Scalar::min(remaining, max_stored_block_size);
    const U16 block_size = U16(length);
    bytes[0] = U8(length == remaining);
    Data::write<Data::ByteOrder::Little>(Data::cast<U16>(bytes + 1), block_size);
    Data::write<Data::ByteOrder::Little>(Data::cast<U16>(bytes + 3), U16(~block_size));
    bytes += stored_block_header_size;
    if (length != 0) {
      Data::copy(bytes, source.get_data() + position, length);
    }

    bytes += length;
    position += length;
    remaining -= length;
  } while (remaining != 0);

  return finish_stream(source, output, size - zlib_wrapper_size);
}

static auto deflate_fixed_empty(Access::Bytes output) -> Storage::Option<Count> {
  constexpr Count payload_size = 2;
  if (output.get_size() < zlib_wrapper_size + payload_size) [[unlikely]] {
    return {};
  }

  // With no input bytes, the fixed block only needs its terminating symbol.
  auto payload = output.get_data() + zlib_header_size;
  payload[0] = 0x03;
  payload[1] = 0;
  return finish_stream(View::Bytes(), output, payload_size);
}

constexpr auto collect_lz77_tokens(
    View::Bytes source,
    Count search_depth,
    Lz77& lz77,
    Thread::Vector<Token>& tokens,
    Storage::Vector<U32, deflate_literal_len_count>& literal_len_frequencies,
    Storage::Vector<U32, deflate_distance_count>& distance_frequencies) -> void {
  // Matches at least this long emit immediately because another chain search is
  // unlikely to recover its cost. The threshold follows the zlib level 6 lazy
  // matching heuristic.
  constexpr Count lazy_match_threshold = 32;

  Count position = 0;
  while (position < source.get_size()) {
    auto match = lz77.find_match_and_insert(source, position, search_depth);

    // Lazy matching: for short matches, check whether position+1 yields a
    // longer one. If so, emit a literal at position and take the better match
    // from position+1.
    const Count match_length = match.get_length();
    const Count source_size = source.get_size();
    if (match_length >= Lz77::min_match && match_length < lazy_match_threshold &&
        position + 1 < source_size) {
      auto next_match = lz77.find_match_and_insert(source, position + 1, search_depth);
      if (next_match.get_length() > match.get_length()) {
        tokens.insert(Token(U8(source[position])));
        literal_len_frequencies[Count(source[position])]++;
        position++;
        match = next_match;
      }
    }

    if (match.get_length() >= Lz77::min_match) {
      const auto distance_encoding = encode_distance(match.get_distance());
      tokens.insert(Token(match.get_length(), distance_encoding));
      literal_len_frequencies[length_encoding_table[match.get_length() - Lz77::min_match]
                                  .get_symbol()]++;
      distance_frequencies[distance_encoding.get_symbol()]++;

      // Insert the last position of the match so the next block has a
      // previous distance candidate. Without this, long matches skip
      // intermediate positions and the next block's nearest chain entry is
      // match_length
      // bytes back, which costs extra bits on the distance code for every
      // subsequent match in a run (e.g., gradient rows after Up filtering).
      const Count last_position = position + match.get_length() - 1;
      if (last_position + Lz77::min_match < source.get_size()) {
        lz77.insert(source, last_position);
      }

      position += match.get_length();
    } else {
      tokens.insert(Token(U8(source[position])));
      literal_len_frequencies[Count(source[position])]++;
      position++;
    }
  }
}

constexpr auto emit_lz77_tokens(
    View::Vector<Token> tokens,
    BitStream::Writer& writer,
    const Huffman& literal_table,
    const Huffman& distance_table) -> void {
  const auto* token_data = tokens.get_data();
  for (Count i = 0; i < tokens.get_size(); i++) {
    const Token& token = token_data[i];
    if (token.is_match()) {
      const auto& length_encoding = length_encoding_table[token.get_length() - Lz77::min_match];
      auto literal_code = literal_table.encode_symbol(length_encoding.get_symbol());
      writer.write_code(literal_code.get_code(), literal_code.get_length());
      writer.write_bits(length_encoding.get_extra_value(), length_encoding.get_extra_bits());

      auto distance_code = distance_table.encode_symbol(token.get_distance_symbol());
      writer.write_code(distance_code.get_code(), distance_code.get_length());
      writer.write_bits(token.get_extra_value(), token.get_extra_bits());
    } else {
      auto literal_code = literal_table.encode_symbol(Count(token.get_literal()));
      writer.write_code(literal_code.get_code(), literal_code.get_length());
    }
  }
}

static auto deflate_dynamic(View::Bytes source, Access::Bytes output, Count search_depth)
    -> Storage::Option<Count> {
  Lz77 lz77;
  Storage::Vector<U32, deflate_distance_count> distance_frequencies;
  Storage::Vector<U32, deflate_literal_len_count> literal_len_frequencies;

  // Every block emits symbol 256 as its terminator. Seed that frequency so
  // length generation cannot omit its code before any source tokens are read.
  literal_len_frequencies[256] = 1;

  // Matches use one token for several source bytes. Reserve for that case and
  // let the token vector grow when the input has more literals.
  Thread::Vector<Token> tokens(source.get_size() / Lz77::min_match + 64);
  collect_lz77_tokens(
      source, search_depth, lz77, tokens, literal_len_frequencies, distance_frequencies);

  Storage::Vector<U8, deflate_literal_len_count> literal_len_lengths;
  Storage::Vector<U8, deflate_distance_count> distance_lengths;
  Bool distance_found = False;
  Count literal_index = 0;
  Count distance_index = 0;

  // Each output has the same fixed extent as its frequency table and both are
  // below Huffman's symbol limit. Those local types establish the geometry
  // required by the unchecked length generator.
  Huffman::compute_lengths(literal_len_frequencies.get_view(), literal_len_lengths.get_access());
  Huffman::compute_lengths(distance_frequencies.get_view(), distance_lengths.get_access());

  if (literal_len_lengths[256] == 0) {
    literal_len_lengths[256] = 1;
  }

  for (Count i = 0; i < deflate_distance_count; i++) {
    if (distance_lengths[i] > 0) {
      distance_found = True;
      break;
    }
  }

  if (!distance_found) {
    distance_lengths[0] = 1;
  }

  const Huffman literal_len_table(literal_len_lengths.get_view());
  const Huffman distance_table(distance_lengths.get_view());

  for (Count i = deflate_literal_len_count - 1; i > 256; i--) {
    if (literal_len_lengths[i] > 0) {
      literal_index = i - 256;
      break;
    }
  }

  for (Count i = deflate_distance_count - 1; i > 0; i--) {
    if (distance_lengths[i] > 0) {
      distance_index = i;
      break;
    }
  }

  BitStream::Writer writer(output.slice(zlib_header_size, output.get_size() - zlib_wrapper_size));
  writer.write_bits(0x01, 1);
  writer.write_bits(U32(Codes::BlockType::DynamicHuffman), 2);
  write_dynamic_block_header(
      writer, literal_len_lengths.get_view(), literal_index, distance_lengths.get_view(),
      distance_index);

  // Emit the cached token stream
  emit_lz77_tokens(tokens.get_view(), writer, literal_len_table, distance_table);

  const auto end = literal_len_table.encode_symbol(256);
  writer.write_code(end.get_code(), end.get_length());
  writer.flush();
  if (!writer.is_valid()) [[unlikely]] {
    return {};
  }

  return finish_stream(source, output, writer.get_size());
}

auto Deflate::get_bound(Count source_size) -> Storage::Option<Count> {
  Count block_count = source_size / max_stored_block_size;
  if (source_size == 0 || source_size % max_stored_block_size != 0) {
    ++block_count;
  }

  const Count overhead = zlib_wrapper_size + block_count * stored_block_header_size;
  if (source_size > Count(-1) - overhead) [[unlikely]] {
    return {};
  }

  return source_size + overhead;
}

auto Deflate::deflate(View::Bytes source, Access::Bytes destination, Level level)
    -> Storage::Option<Count> {
  if (destination.get_size() < zlib_wrapper_size) [[unlikely]] {
    return {};
  }

  const auto encode = [&](Count stored_size) -> Storage::Option<Count> {
    // Literal input can require one token per byte. Use stored blocks when that
    // token array cannot fit or the match search cannot represent the offsets.
    constexpr Count token_limit = Allocator::largest_block_size / sizeof(Token);
    constexpr Count search_limit = Math::Scalar::min(Count(U32(-1)), token_limit);
    if (level == Level::None || source.get_size() > search_limit) {
      return deflate_stored(source, destination, stored_size);
    }

    if (source.is_empty()) {
      return deflate_fixed_empty(destination);
    }

    if (level != Level::Default && level != Level::Best) [[unlikely]] {
      const auto describe = [&](Diagnostics::Message& message) {
        message << "Compression: unknown compression level "_view << U8(level)
                << " requested, defaulting to Level::Default"_view;
      };

      Diagnostics::Message::write<128>(Diagnostics::Log::Level::Warning, describe);
    }

    constexpr Count default_search_depth = 8;
    constexpr Count best_search_depth = 128;
    const Count search_depth = level == Level::Best ? best_search_depth : default_search_depth;
    const auto output = destination.slice(0, stored_size);
    const auto compressed = deflate_dynamic(source, output, search_depth);
    if (compressed) {
      return compressed;
    }

    return deflate_stored(source, destination, stored_size);
  };

  const auto reject = [] { return Storage::Option<Count>(); };

  return get_bound(source.get_size()).visit(encode, reject);
}
