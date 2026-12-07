// # Tetrodotoxin
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/compression/deflate.hpp"

#include "perimortem/compression/bit_stream/reader.hpp"
#include "perimortem/compression/bit_stream/writer.hpp"
#include "perimortem/compression/huffman.hpp"
#include "perimortem/compression/lz77.hpp"
#include "perimortem/core/data.hpp"
#include "perimortem/core/diagnostics/log.hpp"
#include "perimortem/core/diagnostics/message.hpp"
#include "perimortem/core/math/scalar.hpp"
#include "perimortem/core/storage/bytes.hpp"
#include "perimortem/core/storage/vector.hpp"
#include "perimortem/core/view/null_terminated.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Compression;
using namespace Perimortem::Memory;

// Distance codes zero through twenty nine use base distances and extra bits.
constexpr Storage::Vector<U16, 30> distance_base = {{
  1,    2,    3,    4,    5,    7,    9,    13,    17,    25,
  33,   49,   65,   97,   129,  193,  257,  385,   513,   769,
  1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577,
}};

// RFC 1951 requires dynamic headers to transmit code length code lengths in
// this order. The permutation places repeat symbols and central bit lengths
// first so HCLEN can omit a zero suffix. Encoder and decoder must not
// substitute numeric symbol order.
constexpr Storage::Vector<U8, 19> code_length_order = {{
  16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15,
}};

constexpr Count deflate_literal_len_count = 286;
constexpr Count deflate_distance_count = 30;

enum class BlockType : U8 {
  Stored = 0,
  FixedHuffman = 1,
  DynamicHuffman = 2,
};

enum class Encodings : U16 {
  Standard = 15,
  Repeat = 16,
  ShortZeros = 17,
  LongZeros = 18,
};

// DEFLATE represents a match length or distance as one alphabet symbol plus a
// variable width remainder. Keeping that symbol, width and remainder together
// lets the precomputed length table and distance conversion feed the bit writer
// without repeating code specific arithmetic.
class BackReferenceEncoding {
 public:
  constexpr BackReferenceEncoding()
      : symbol(0), extra_bits(0), extra_value(0) {}
  constexpr BackReferenceEncoding(
      Count symbol,
      U32 extra_value,
      Count extra_bits)
      : symbol(symbol), extra_bits(extra_bits), extra_value(extra_value) {}

  auto get_symbol() const -> Count { return symbol; }
  auto get_extra_value() const -> U32 { return extra_value; }
  auto get_extra_bits() const -> Count { return extra_bits; }

  // Length codes 257 through 285 use base lengths and extra bits.
  static constexpr Storage::Vector<U16, 29> length_base = {{
    3,  4,  5,  6,  7,  8,  9,  10, 11,  13,  15,  17,  19,  23,  27,
    31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258,
  }};

  static constexpr Storage::Vector<U8, 29> length_extra_bits = {{
    0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2,
    2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0,
  }};

  // Builds a table indexed by match length minus `Lz77::min_match`. Runtime
  // encoding can then resolve every valid length from 3 through 258 with one
  // lookup instead of scanning the 29 length codes.
  static constexpr auto build_length_encoding_table()
      -> Storage::Vector<BackReferenceEncoding, 256> {
    constexpr Count length_symbol_offset = 257;
    Storage::Vector<BackReferenceEncoding, 256> table;
    for (Count i = Lz77::min_match; i <= Lz77::max_match; i++) {
      Count code = 0;
      for (Count j = length_base.get_size() - 1; j > 0; j--) {
        if (i >= length_base[j]) {
          code = j;
          break;
        }
      }

      table[i - Lz77::min_match] = BackReferenceEncoding(
          length_symbol_offset + code, U32(i - length_base[code]),
          length_extra_bits[code]);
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
      : length(0),
        extra_value(0),
        distance_symbol(0),
        extra_bits(0),
        literal(literal_value) {}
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

// Returns True only for a complete zlib header using Deflate with a valid
// FCHECK value and no preset dictionary. These stream boundaries apply in
// release builds before the bit reader consumes payload data.
constexpr auto validate_header(View::Bytes source) -> Bool {
  constexpr Count deflate_min_input_size = 7;
  constexpr U8 deflate_compression_method = 8;
  constexpr U32 deflate_fcheck_modulus = 31;
  if (source.get_size() < deflate_min_input_size) [[unlikely]] {
    Diagnostics::Log::error(
        "Compression: Input too short to be a valid deflate stream"_view);
    return False;
  }

  U8 deflate_cmf = source[0];
  U8 deflate_flag = source[1];
  if ((deflate_cmf & 0x0F) != deflate_compression_method) [[unlikely]] {
    Diagnostics::Log::error(
        "Compression: Unsupported compression method in deflate header"_view);
    return False;
  }

  if (((U32(deflate_cmf) * 256 + deflate_flag) % deflate_fcheck_modulus) != 0)
      [[unlikely]] {
    Diagnostics::Log::error(
        "Compression: Deflate header integrity check failed"_view);
    return False;
  }

  if (deflate_flag & 0x20) [[unlikely]] {
    Diagnostics::Log::error(
        "Compression: Preset dictionary is not supported"_view);
    return False;
  }

  return True;
}

// Emit the zlib CMF and FLG bytes for Deflate with a 32 KiB window, default
// compression policy, no dictionary, and a valid FCHECK remainder.
constexpr auto write_header(Thread::Bytes& output) -> void {
  output.concat("\x78\x9c"_view);
}

// Compute the zlib trailer's Adler32 over uncompressed bytes. The standard 5552
// byte batches amortize modulus operations while bounding both running sums.
constexpr auto calculate_checksum(View::Bytes data) -> U32 {
  constexpr U64 adler_modulus = 65521;
  constexpr Count batch_size = 5552;
  U64 s1 = 1;
  U64 s2 = 0;
  const U8* source_pointer = data.get_data();
  Count remaining = data.get_size();
  while (remaining >= batch_size) {
    for (Count i = 0; i < batch_size; i++) {
      s1 += source_pointer[i];
      s2 += s1;
    }

    s1 %= adler_modulus;
    s2 %= adler_modulus;
    source_pointer += batch_size;
    remaining -= batch_size;
  }

  for (Count i = 0; i < remaining; i++) {
    s1 += source_pointer[i];
    s2 += s1;
  }

  s1 %= adler_modulus;
  s2 %= adler_modulus;
  return U32((s2 << 16) | s1);
}

// O(1) distance encoding through bit width arithmetic.
constexpr auto encode_distance(Count d) -> BackReferenceEncoding {
  if (d <= 2) {
    return BackReferenceEncoding(d - 1, 0, 0);
  }

  const Count msb = Count(31 - __builtin_clzg(U32(d - 1), 32));
  const Count code = 2 * msb + (((d - 1) >> (msb - 1)) & 1);
  const Count extra_bits = msb - 1;
  return BackReferenceEncoding(code, U32(d - distance_base[code]), extra_bits);
}

constexpr auto inflate_symbols(
    const Huffman& literal_table,
    const Huffman& distance_table,
    BitStream::Reader& reader,
    Thread::Bytes& output) -> Bool {
  constexpr U16 end_of_block_symbol = 256;
  constexpr U16 length_code_start = 257;
  while (reader.is_valid()) {
    U16 symbol = literal_table.decode_symbol(reader);
    if (symbol == Huffman::invalid_symbol) [[unlikely]] {
      return False;
    }

    if (symbol < end_of_block_symbol) {
      output.append(U8(symbol));
      continue;
    }

    if (symbol == end_of_block_symbol) {
      return True;
    }

    Count length_code = symbol - length_code_start;
    if (length_code >= BackReferenceEncoding::length_base.get_size())
        [[unlikely]] {
      return False;
    }

    Count match_length =
        BackReferenceEncoding::length_base[length_code] +
        reader.read_code(BackReferenceEncoding::length_extra_bits[length_code]);

    U16 distance_symbol = distance_table.decode_symbol(reader);
    if (distance_symbol >= distance_base.get_size()) [[unlikely]] {
      return False;
    }

    constexpr Storage::Vector<U8, 30> distance_extra_bits = {{
      0, 0, 0, 0, 1, 1, 2, 2,  3,  3,  4,  4,  5,  5,  6,
      6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13,
    }};

    // A Deflate distance addresses bytes already emitted. Reject a distance
    // before the output start prior to subtraction or output growth.
    Count match_offset = distance_base[distance_symbol] +
                         reader.read_code(distance_extra_bits[distance_symbol]);
    if (match_offset > output.get_size()) [[unlikely]] {
      return False;
    }

    // Keep offsets across resize because growing output may relocate its
    // storage. The match source begins `match_offset` bytes before the newly
    // appended range and remains available after that relocation.
    Count write_start = output.get_size();
    Count copy_start = write_start - match_offset;
    output.resize(output.get_size() + match_length);

    // When the offset points back far enough that it contains the whole match
    // it's safe to just copy it as one block.
    //
    // TODO: When the blocks overlap we should be able to copy up to the overlap
    // and then resolve the rest of the overlap.
    auto bytes = output.get_access().get_data();
    if (match_offset >= match_length) {
      Data::copy(bytes + write_start, bytes + copy_start, match_length);
      continue;
    }

    // Deflate permits overlap by repeating the `match_offset` seed bytes. Copy
    // that seed into forward chunks rather than requesting one overlapping bulk
    // transfer.
    for (Count i = 0; i < match_length; i += match_offset) {
      Data::copy(
          bytes + write_start + i, bytes + copy_start,
          Math::Scalar::min(match_offset, match_length - i));
    }
  }

  return False;
}

constexpr auto inflate_stored(BitStream::Reader& reader, Thread::Bytes& output)
    -> Bool {
  constexpr Count stored_block_header_size = 4;
  constexpr U16 stored_block_complement_check = 0xFFFF;

  const auto block_header = reader.read_raw_bytes(stored_block_header_size);
  if (!reader.is_valid()) [[unlikely]] {
    return False;
  }

  U16 block_length =
      Data::read<Data::ByteOrder::Little, U16>(block_header.get_data());
  U16 block_length_complement =
      Data::read<Data::ByteOrder::Little, U16>(block_header.get_data() + 2);
  if (U16(block_length ^ block_length_complement) !=
      stored_block_complement_check) [[unlikely]] {
    return False;
  }

  auto block_data = reader.read_raw_bytes(block_length);
  if (!reader.is_valid()) [[unlikely]] {
    return False;
  }

  output.concat(block_data);
  return True;
}

constexpr auto inflate_fixed(BitStream::Reader& reader, Thread::Bytes& output)
    -> Bool {
  constexpr Huffman literal_table = Huffman::make_fixed_literal();
  constexpr Huffman distance_table = Huffman::make_fixed_distance();
  return inflate_symbols(literal_table, distance_table, reader, output);
}

// Huffman construction indexes fixed tables without repeating length checks.
// Dynamic headers cross the untrusted stream boundary here, so establish the
// symbol limit, code width and Kraft inequality before constructing any table.
constexpr auto valid_huffman_lengths(View::Vector<U8> lengths) -> Bool {
  if (lengths.get_size() > Huffman::max_symbol_count) {
    return False;
  }

  const auto* values = lengths.get_data();
  Count kraft_sum = 0;
  for (Count index = 0; index < lengths.get_size(); index++) {
    const Count length = values[index];
    if (length > Huffman::max_code_bits) {
      return False;
    }

    if (length > 0) {
      kraft_sum += Count(1) << (Huffman::max_code_bits - length);
    }
  }

  return kraft_sum <= (Count(1) << Huffman::max_code_bits);
}

constexpr auto inflate_dynamic(BitStream::Reader& reader, Thread::Bytes& output)
    -> Bool {
  Count literal_code_count = reader.read_code(5) + 257;
  Count distance_code_count = reader.read_code(5) + 1;
  Count huffman_code_count = reader.read_code(4) + 4;
  if (!reader.is_valid()) [[unlikely]] {
    return False;
  }

  Storage::Vector<U8, code_length_order.get_size()> huffman_lengths;
  for (Count i = 0; i < huffman_code_count; i++) {
    huffman_lengths[code_length_order[i]] = U8(reader.read_code(3));
  }

  if (!valid_huffman_lengths(huffman_lengths)) [[unlikely]] {
    Diagnostics::Log::error(
        "Compression: code-length Huffman table violates its bounded prefix code contract"_view);
    return False;
  }

  const auto dynamic_table = Huffman(huffman_lengths);
  Count total_codes = literal_code_count + distance_code_count;
  Storage::Vector<U8, Huffman::max_symbol_count> actual_literal_len_lengths;

  Count decode_index = 0;
  while (decode_index < total_codes && reader.is_valid()) {
    U16 symbol = dynamic_table.decode_symbol(reader);
    if (symbol == Huffman::invalid_symbol) [[unlikely]] {
      return False;
    }

    U8 value = 0;
    Count element_count = Count(-1);
    switch (symbol) {
    case 0 ... U16(Encodings::Standard):
      value = U8(symbol);
      element_count = 1;
      break;
    case U16(Encodings::Repeat):
      if (decode_index == 0) [[unlikely]] {
        Diagnostics::Log::error(
            "Compression: dynamic block repeats a code length before defining one"_view);
        return False;
      }

      value = actual_literal_len_lengths[decode_index - 1];
      element_count = reader.read_code(2) + 3;
      break;
    case U16(Encodings::ShortZeros):
      value = 0;
      element_count = reader.read_code(3) + 3;
      break;
    case U16(Encodings::LongZeros):
      value = 0;
      element_count = reader.read_code(7) + 11;
      break;
    default:
      return False;
    }

    if (!reader.is_valid()) [[unlikely]] {
      return False;
    }

    if (decode_index > total_codes ||
        element_count > total_codes - decode_index) [[unlikely]] {
      Diagnostics::Log::error(
          "Compression: dynamic block code-length sequence overruns total code count"_view);
      return False;
    }

    Data::set(
        actual_literal_len_lengths.get_access().get_data() + decode_index,
        value, element_count);
    decode_index += element_count;
  }

  if (!reader.is_valid()) [[unlikely]] {
    return False;
  }

  const auto literal_symbols =
      actual_literal_len_lengths.get_view().slice(0, literal_code_count);
  const auto distance_symbols =
      actual_literal_len_lengths.get_view().slice(literal_code_count);

  if (!valid_huffman_lengths(literal_symbols)) [[unlikely]] {
    Diagnostics::Log::error(
        "Compression: literal/length Huffman table violates Kraft inequality"_view);
    return False;
  }

  if (!valid_huffman_lengths(distance_symbols)) [[unlikely]] {
    Diagnostics::Log::error(
        "Compression: distance Huffman table violates Kraft inequality"_view);
    return False;
  }

  const Huffman literal_table(literal_symbols);
  const Huffman distance_table(distance_symbols);
  return inflate_symbols(literal_table, distance_table, reader, output);
}

constexpr auto write_checksum(Thread::Bytes& output, View::Bytes source)
    -> void {
  U32 checksum = calculate_checksum(source);

  output.resize(output.get_size() + sizeof(U32));
  Data::write<Data::ByteOrder::Big>(
      Data::cast<U32>(
          output.get_access().get_data() + output.get_size() - sizeof(U32)),
      checksum);
}

constexpr auto test_checksum(View::Bytes stream, View::Bytes source) -> Bool {
  U32 stream_checksum = calculate_checksum(stream);

  U32 checksum = Data::read<Data::ByteOrder::Big, U32>(
      source.get_data() + source.get_size() - sizeof(U32));
  if (stream_checksum != checksum) [[unlikely]] {
    Diagnostics::Message<128> error_message(Diagnostics::Log::Level::Error);
    error_message << "Compression: Adler-32 checksum mismatch. checksum="_view
                  << checksum << " stream_checksum="_view << stream_checksum;
    return False;
  }

  return True;
}

constexpr auto write_lz77_block(
    View::Bytes source,
    Count search_depth,
    Lz77& lz77,
    BitStream::Writer& writer,
    const Huffman& literal_table,
    const Huffman& distance_table) -> void {
  Count position = 0;
  while (position < source.get_size()) {
    auto match = lz77.find_match_and_insert(source, position, search_depth);
    if (match.get_length() >= Lz77::min_match) {
      const auto& length_encoding =
          length_encoding_table[match.get_length() - Lz77::min_match];
      auto literal_code =
          literal_table.encode_symbol(length_encoding.get_symbol());
      writer.write_code(literal_code.get_code(), literal_code.get_length());
      writer.write_bits(
          length_encoding.get_extra_value(), length_encoding.get_extra_bits());

      const auto distance_encoding = encode_distance(match.get_distance());
      auto distance_code =
          distance_table.encode_symbol(distance_encoding.get_symbol());
      writer.write_code(distance_code.get_code(), distance_code.get_length());
      writer.write_bits(
          distance_encoding.get_extra_value(),
          distance_encoding.get_extra_bits());
      position += match.get_length();
    } else {
      auto literal_code = literal_table.encode_symbol(Count(source[position]));
      writer.write_code(literal_code.get_code(), literal_code.get_length());
      position++;
    }
  }
}

constexpr auto write_deflate_footer(
    BitStream::Writer& writer,
    const Huffman& literal_table,
    Thread::Bytes& output,
    View::Bytes source) -> void {
  constexpr Count end_of_block = 256;
  auto eob_code = literal_table.encode_symbol(end_of_block);

  writer.write_code(eob_code.get_code(), eob_code.get_length());
  writer.flush();
  write_checksum(output, source);
}

constexpr auto rle_encode_code_lengths(
    View::Vector<U8> literal_len_lengths,
    View::Vector<U8> distance_lengths,
    Storage::Vector<RleEntry, 320>& output) -> Count {
  const Count literal_length_count = literal_len_lengths.get_size();
  const auto* literal_data = literal_len_lengths.get_data();
  const auto* distance_data = distance_lengths.get_data();
  auto lengths_at = [&](Count index) -> U8 {
    return index < literal_length_count
               ? literal_data[index]
               : distance_data[index - literal_length_count];
  };

  const Count total = literal_length_count + distance_lengths.get_size();
  Count count = 0;
  Count position = 0;
  while (position < total) {
    U8 length = lengths_at(position);
    if (length == 0) {
      Count run = 1;
      while (position + run < total && lengths_at(position + run) == 0 &&
             run < 138) {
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
      while (position + run < total && lengths_at(position + run) == length &&
             run < 6) {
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
      View::Vector<U8>(distance_lengths.get_data()[0], distance_index + 1),
      rle);

  Storage::Vector<U32, code_length_order.get_size()> meta_freq;
  for (Count i = 0; i < code_length_order.get_size(); i++) {
    meta_freq[i] = 0;
  }

  for (Count i = 0; i < rle_count; i++) {
    meta_freq[rle[i].get_symbol()]++;
  }

  Storage::Vector<U8, code_length_order.get_size()> meta_lengths;
  // These fixed arrays have equal extents below Huffman's symbol limit. Their
  // types establish the geometry required by the unchecked length generator.
  Huffman::compute_lengths(meta_freq.get_view(), meta_lengths.get_access());

  // Trim trailing zero length entries from the meta table.
  // The minimum allowed is 4, so we stop at index 3.
  const Huffman meta_table(meta_lengths.get_view());
  Count code_length = code_length_order.get_size() - 1;
  while (code_length > 3 && meta_lengths[code_length_order[code_length]] == 0) {
    code_length--;
  }

  writer.write_bits(U32(literal_index), 5);
  writer.write_bits(U32(distance_index), 5);
  writer.write_bits(U32(code_length - 3), 4);
  for (Count i = 0; i <= code_length; i++) {
    writer.write_bits(meta_lengths[code_length_order[i]], 3);
  }

  for (Count i = 0; i < rle_count; i++) {
    auto meta_code = meta_table.encode_symbol(rle[i].get_symbol());
    writer.write_code(meta_code.get_code(), meta_code.get_length());
    writer.write_bits(rle[i].get_extra_value(), rle[i].get_extra_bits());
  }
}

constexpr auto deflate_stored(View::Bytes source) -> Thread::Bytes {
  constexpr Count max_stored_block_size = 1 << 16;
  constexpr Count deflate_header_size = 2;
  constexpr Count stored_block_header_size = 5;
  const Count block_count = source.get_size() / max_stored_block_size + 1;

  const Count output_size = deflate_header_size +
                            block_count * stored_block_header_size +
                            source.get_size() + sizeof(U32);

  Thread::Bytes output{};
  output.ensure_capacity(output_size);
  write_header(output);
  for (Count i = 0; i <= source.get_size();) {
    const Count block_size =
        Math::Scalar::min(source.get_size() - i, max_stored_block_size);
    const U8 is_final_block =
        (i + block_size >= source.get_size()) ? 0x01 : 0x00;

    output.append(U8(is_final_block));
    output.append(U8(block_size & 0xFF));
    output.append(U8((block_size >> 8) & 0xFF));
    output.append(U8((~block_size) & 0xFF));
    output.append(U8(((~block_size) >> 8) & 0xFF));
    if (block_size > 0) {
      output.concat(source.slice(i, block_size));
    }

    if (is_final_block) {
      break;
    }

    i += block_size;
  }

  write_checksum(output, source);
  return output;
}

constexpr auto deflate_fixed(View::Bytes source, Count search_depth)
    -> Thread::Bytes {
  constexpr Huffman literal_table = Huffman::make_fixed_literal();
  constexpr Huffman distance_table = Huffman::make_fixed_distance();

  Thread::Bytes output{};
  output.ensure_capacity(source.get_size() + 128);
  write_header(output);

  BitStream::Writer writer(output);
  writer.write_bits(0x01, 1);
  writer.write_bits(U32(BlockType::FixedHuffman), 2);
  if (source.get_size() > 0) {
    Lz77 lz77;
    write_lz77_block(
        source, search_depth, lz77, writer, literal_table, distance_table);
  }

  write_deflate_footer(writer, literal_table, output, source);
  return output;
}

constexpr auto collect_lz77_tokens(
    View::Bytes source,
    Count search_depth,
    Lz77& lz77,
    Thread::Vector<Token>& tokens,
    Storage::Vector<U32, deflate_literal_len_count>& literal_len_frequencies,
    Storage::Vector<U32, deflate_distance_count>& distance_frequencies)
    -> void {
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
    if (match.get_length() >= Lz77::min_match &&
        match.get_length() < lazy_match_threshold &&
        position + 1 < source.get_size()) {
      auto next_match =
          lz77.find_match_and_insert(source, position + 1, search_depth);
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
      literal_len_frequencies
          [length_encoding_table[match.get_length() - Lz77::min_match]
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
      const auto& length_encoding =
          length_encoding_table[token.get_length() - Lz77::min_match];
      auto literal_code =
          literal_table.encode_symbol(length_encoding.get_symbol());
      writer.write_code(literal_code.get_code(), literal_code.get_length());
      writer.write_bits(
          length_encoding.get_extra_value(), length_encoding.get_extra_bits());

      auto distance_code =
          distance_table.encode_symbol(token.get_distance_symbol());
      writer.write_code(distance_code.get_code(), distance_code.get_length());
      writer.write_bits(token.get_extra_value(), token.get_extra_bits());
    } else {
      auto literal_code =
          literal_table.encode_symbol(Count(token.get_literal()));
      writer.write_code(literal_code.get_code(), literal_code.get_length());
    }
  }
}

constexpr auto deflate_dynamic(View::Bytes source, Count search_depth)
    -> Thread::Bytes {
  if (source.is_empty()) {
    return deflate_fixed(source, search_depth);
  }

  Lz77 lz77;
  Storage::Vector<U32, deflate_distance_count> distance_frequencies;
  Storage::Vector<U32, deflate_literal_len_count> literal_len_frequencies;

  // Every block emits symbol 256 as its terminator. Seed that frequency so
  // length generation cannot omit its code before any source tokens are read.
  literal_len_frequencies[256] = 1;

  // Single lz77 pass to collect tokens and count frequencies simultaneously.
  // Worst case token count is one per min_match bytes but in practice back
  // references make it much smaller so this is a generous upper bound.
  Thread::Vector<Token> tokens(source.get_size() / Lz77::min_match + 64);
  collect_lz77_tokens(
      source, search_depth, lz77, tokens, literal_len_frequencies,
      distance_frequencies);

  Storage::Vector<U8, deflate_literal_len_count> literal_len_lengths;
  Storage::Vector<U8, deflate_distance_count> distance_lengths;
  Bool distance_found = False;
  Count literal_index = 0;
  Count distance_index = 0;
  // Each output has the same fixed extent as its frequency table and both are
  // below Huffman's symbol limit. Those local types establish the geometry
  // required by the unchecked length generator.
  Huffman::compute_lengths(
      literal_len_frequencies.get_view(), literal_len_lengths.get_access());
  Huffman::compute_lengths(
      distance_frequencies.get_view(), distance_lengths.get_access());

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

  Thread::Bytes output{};
  output.ensure_capacity(source.get_size() / 2 + 1024);
  write_header(output);

  BitStream::Writer writer(output);
  writer.write_bits(0x01, 1);
  writer.write_bits(U32(BlockType::DynamicHuffman), 2);
  write_dynamic_block_header(
      writer, literal_len_lengths.get_view(), literal_index,
      distance_lengths.get_view(), distance_index);

  // Emit the cached token stream
  emit_lz77_tokens(
      tokens.get_view(), writer, literal_len_table, distance_table);

  write_deflate_footer(writer, literal_len_table, output, source);
  return output;
}

static auto inflate_stream(
    const View::Bytes source,
    Count capacity_hint,
    Bool checksum_required) -> Storage::Option<Thread::Bytes> {
  if (!validate_header(source)) {
    return {};
  }

  BitStream::Reader reader{source.slice(2, source.get_size() - 6)};
  Thread::Bytes output{};
  output.ensure_capacity(
      capacity_hint > 0 ? capacity_hint : source.get_size() * 4);

  Bool final_block = False;
  while (reader.is_valid() && !final_block) {
    final_block = reader.read_code(1);

    auto block_type = BlockType(reader.read_code(2));
    switch (block_type) {
    case BlockType::Stored:
      if (!inflate_stored(reader, output)) {
        Diagnostics::Log::error(
            "Compression: stored block decompression failed"_view);
        return {};
      }

      break;
    case BlockType::FixedHuffman:
      if (!inflate_fixed(reader, output)) {
        Diagnostics::Log::error(
            "Compression: fixed Huffman block decompression failed"_view);
        return {};
      }

      break;
    case BlockType::DynamicHuffman:
      if (!inflate_dynamic(reader, output)) {
        Diagnostics::Log::error(
            "Compression: dynamic Huffman block decompression failed"_view);
        return {};
      }

      break;
    default:
      Diagnostics::Log::error(
          "Compression: unknown block type in deflate stream"_view);
      return {};
    }
  }

  if (!reader.is_valid()) [[unlikely]] {
    return {};
  }

  if (checksum_required && !test_checksum(output, source)) {
    return {};
  }

  return Data::take(output);
}

auto Deflate::inflate(const View::Bytes source, Count capacity_hint)
    -> Storage::Option<Thread::Bytes> {
  return inflate_stream(source, capacity_hint, True);
}

auto Deflate::inflate_without_checksum(
    const View::Bytes source,
    Count capacity_hint) -> Storage::Option<Thread::Bytes> {
  return inflate_stream(source, capacity_hint, False);
}

auto Deflate::deflate(View::Bytes source, Level level) -> Thread::Bytes {
  constexpr Count default_search_depth = 8;
  constexpr Count best_search_depth = 128;
  switch (level) {
  case Level::None:
    return deflate_stored(source);
  case Level::Default:
    return deflate_dynamic(source, default_search_depth);
  case Level::Best:
    return deflate_dynamic(source, best_search_depth);
  default: {
    Diagnostics::Message<128> warning_message(Diagnostics::Log::Level::Warning);
    warning_message << "Compression: unknown compression level "_view
                    << U8(level)
                    << " requested, defaulting to Level::Default"_view;
    return deflate_dynamic(source, default_search_depth);
  }
  }
}
