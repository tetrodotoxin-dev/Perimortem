// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/compression/inflation.hpp"

#include "perimortem/compression/bit_stream/reader.hpp"
#include "perimortem/compression/codes.hpp"
#include "perimortem/compression/huffman.hpp"
#include "perimortem/compression/zlib.hpp"
#include "perimortem/core/data.hpp"
#include "perimortem/core/diagnostics/log.hpp"
#include "perimortem/core/diagnostics/message.hpp"
#include "perimortem/core/math/scalar.hpp"
#include "perimortem/core/storage/vector.hpp"
#include "perimortem/core/view/null_terminated.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Compression;

static auto inflate_symbols(
    const Huffman& literal_table,
    const Huffman& distance_table,
    BitStream::Reader& reader,
    Access::Bytes output,
    Count& written) -> Bool {
  constexpr U16 end_of_block_symbol = 256;
  constexpr U16 length_code_start = 257;
  const Count capacity = output.get_size();
  while (reader.is_valid()) {
    U16 symbol = literal_table.decode_symbol(reader);
    if (symbol == Huffman::invalid_symbol) [[unlikely]] {
      return False;
    }

    if (symbol < end_of_block_symbol) {
      if (written == capacity) [[unlikely]] {
        return False;
      }

      output.get_data()[written++] = U8(symbol);
      continue;
    }

    if (symbol == end_of_block_symbol) {
      return True;
    }

    Count length_code = symbol - length_code_start;
    if (length_code >= Codes::length_base.get_size()) [[unlikely]] {
      return False;
    }

    Count match_length =
        Codes::length_base[length_code] + reader.read_code(Codes::length_extra_bits[length_code]);

    U16 distance_symbol = distance_table.decode_symbol(reader);
    if (distance_symbol >= Codes::distance_base.get_size()) [[unlikely]] {
      return False;
    }

    constexpr Storage::Vector<U8, 30> distance_extra_bits = {{
      0, 0, 0, 0, 1, 1, 2, 2,  3,  3,  4,  4,  5,  5,  6,
      6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13,
    }};

    Count match_offset = Codes::distance_base[distance_symbol] +
                         reader.read_code(distance_extra_bits[distance_symbol]);
    if (match_offset > written || match_length > capacity - written) [[unlikely]] {
      return False;
    }

    auto destination = output.get_data() + written;
    const auto match = destination - match_offset;
    if (match_offset >= match_length) {
      Data::copy(destination, match, match_length);
    } else if (match_offset == 1) {
      Data::set(destination, *match, match_length);
    } else if (match_length <= match_offset * 4) {
      for (Count i = 0; i < match_length; i += match_offset) {
        Data::copy(destination + i, match, Math::Scalar::min(match_offset, match_length - i));
      }
    } else {
      // Once a full period is written, the decoded prefix can supply longer
      // copies. Each copy ends within that prefix before the destination begins.
      Data::copy(destination, match, match_offset);

      Count copied = match_offset;
      do {
        const Count amount = Math::Scalar::min(copied, match_length - copied);
        Data::copy(destination + copied, destination, amount);
        copied += amount;
      } while (copied < match_length);
    }

    written += match_length;
  }

  return False;
}

static auto inflate_stored(BitStream::Reader& reader, Access::Bytes output, Count& written)
    -> Bool {
  constexpr Count stored_block_header_size = 4;
  constexpr U16 stored_block_complement_check = 0xFFFF;

  const auto block_header = reader.read_raw_bytes(stored_block_header_size);
  if (!reader.is_valid()) [[unlikely]] {
    return False;
  }

  U16 block_length = Data::read<Data::ByteOrder::Little, U16>(block_header.get_data());
  U16 block_length_complement =
      Data::read<Data::ByteOrder::Little, U16>(block_header.get_data() + 2);
  if (U16(block_length ^ block_length_complement) != stored_block_complement_check) [[unlikely]] {
    return False;
  }

  auto block_data = reader.read_raw_bytes(block_length);
  if (!reader.is_valid()) [[unlikely]] {
    return False;
  }

  const Count capacity = output.get_size();
  if (block_length > capacity - written) [[unlikely]] {
    return False;
  }

  if (block_length != 0) {
    Data::copy(output.get_data() + written, block_data.get_data(), block_length);
  }

  written += block_length;
  return True;
}

static auto inflate_fixed(BitStream::Reader& reader, Access::Bytes output, Count& written) -> Bool {
  constexpr Huffman literal_table = Huffman::make_fixed_literal();
  constexpr Huffman distance_table = Huffman::make_fixed_distance();
  return inflate_symbols(literal_table, distance_table, reader, output, written);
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

static auto inflate_dynamic(BitStream::Reader& reader, Access::Bytes output, Count& written)
    -> Bool {
  Count literal_code_count = reader.read_code(5) + 257;
  Count distance_code_count = reader.read_code(5) + 1;
  Count huffman_code_count = reader.read_code(4) + 4;
  if (!reader.is_valid()) [[unlikely]] {
    return False;
  }

  Storage::Vector<U8, Codes::code_length_order.get_size()> huffman_lengths;
  for (Count i = 0; i < huffman_code_count; i++) {
    huffman_lengths[Codes::code_length_order[i]] = U8(reader.read_code(3));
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
    case 0 ... U16(Codes::Encodings::Standard):
      value = U8(symbol);
      element_count = 1;
      break;
    case U16(Codes::Encodings::Repeat):
      if (decode_index == 0) [[unlikely]] {
        Diagnostics::Log::error(
            "Compression: dynamic block repeats a code length before defining one"_view);
        return False;
      }

      value = actual_literal_len_lengths[decode_index - 1];
      element_count = reader.read_code(2) + 3;
      break;
    case U16(Codes::Encodings::ShortZeros):
      value = 0;
      element_count = reader.read_code(3) + 3;
      break;
    case U16(Codes::Encodings::LongZeros):
      value = 0;
      element_count = reader.read_code(7) + 11;
      break;
    default:
      return False;
    }

    if (!reader.is_valid()) [[unlikely]] {
      return False;
    }

    if (decode_index > total_codes || element_count > total_codes - decode_index) [[unlikely]] {
      Diagnostics::Log::error(
          "Compression: dynamic block code-length sequence overruns total code count"_view);
      return False;
    }

    Data::set(
        actual_literal_len_lengths.get_access().get_data() + decode_index, value, element_count);
    decode_index += element_count;
  }

  if (!reader.is_valid()) [[unlikely]] {
    return False;
  }

  const auto literal_symbols = actual_literal_len_lengths.get_view().slice(0, literal_code_count);
  const auto distance_symbols = actual_literal_len_lengths.get_view().slice(literal_code_count);

  if (!valid_huffman_lengths(literal_symbols)) [[unlikely]] {
    Diagnostics::Log::error(
        "Compression: literal/length Huffman table violates Kraft inequality"_view);
    return False;
  }

  if (!valid_huffman_lengths(distance_symbols)) [[unlikely]] {
    Diagnostics::Log::error("Compression: distance Huffman table violates Kraft inequality"_view);
    return False;
  }

  const Huffman literal_table(literal_symbols);
  const Huffman distance_table(distance_symbols);
  return inflate_symbols(literal_table, distance_table, reader, output, written);
}

constexpr auto test_checksum(View::Bytes stream, View::Bytes source) -> Bool {
  U32 stream_checksum = Zlib::calculate_checksum(stream);

  U32 checksum =
      Data::read<Data::ByteOrder::Big, U32>(source.get_data() + source.get_size() - sizeof(U32));
  if (stream_checksum != checksum) [[unlikely]] {
    const auto describe = [&](Diagnostics::Message& message) {
      message << "Compression: Adler-32 checksum mismatch. checksum="_view << checksum
              << " stream_checksum="_view << stream_checksum;
    };

    Diagnostics::Message::write<128>(Diagnostics::Log::Level::Error, describe);
    return False;
  }

  return True;
}

static auto inflate_stream(View::Bytes source, Access::Bytes output) -> Storage::Option<Count> {
  BitStream::Reader reader(source.slice(2, source.get_size() - 6));
  Count written = 0;
  Bool final_block = False;
  while (reader.is_valid() && !final_block) {
    final_block = reader.read_code(1);

    auto block_type = Codes::BlockType(reader.read_code(2));
    switch (block_type) {
    case Codes::BlockType::Stored:
      if (!inflate_stored(reader, output, written)) {
        Diagnostics::Log::error("Compression: stored block decompression failed"_view);
        return {};
      }

      break;
    case Codes::BlockType::FixedHuffman:
      if (!inflate_fixed(reader, output, written)) {
        Diagnostics::Log::error("Compression: fixed Huffman block decompression failed"_view);
        return {};
      }

      break;
    case Codes::BlockType::DynamicHuffman:
      if (!inflate_dynamic(reader, output, written)) {
        Diagnostics::Log::error("Compression: dynamic Huffman block decompression failed"_view);
        return {};
      }

      break;
    default:
      Diagnostics::Log::error("Compression: unknown block type in deflate stream"_view);
      return {};
    }
  }

  if (!reader.is_valid()) [[unlikely]] {
    return {};
  }

  return written;
}

auto Inflation::inflate(View::Bytes source, Access::Bytes destination, Bool checksum_required)
    -> Storage::Option<Count> {
  if (!Zlib::validate_header(source)) {
    return {};
  }

  const auto decoded = inflate_stream(source, destination);
  if (!checksum_required) {
    return decoded;
  }

  const auto validate = [&](Count written) -> Storage::Option<Count> {
    if (!test_checksum(destination.get_view().slice(0, written), source)) [[unlikely]] {
      return {};
    }

    return written;
  };

  const auto reject = [] { return Storage::Option<Count>(); };

  return decoded.visit(validate, reject);
}
