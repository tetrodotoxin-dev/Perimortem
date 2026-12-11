// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/serialization/formats/png.hpp"

#include "toolchain/compile/source_location.hpp"

#include "perimortem/compression/deflate.hpp"
#include "perimortem/compression/inflation.hpp"
#include "perimortem/compression/zlib.hpp"
#include "perimortem/core/algorithm/search.hpp"
#include "perimortem/core/data.hpp"
#include "perimortem/core/diagnostics/log.hpp"
#include "perimortem/core/diagnostics/message.hpp"
#include "perimortem/core/diagnostics/source.hpp"
#include "perimortem/core/math/scalar.hpp"
#include "perimortem/core/storage/bytes.hpp"
#include "perimortem/core/storage/vector.hpp"
#include "perimortem/core/view/null_terminated.hpp"
#include "perimortem/memory/allocator/limits.hpp"
#include "perimortem/memory/matrix.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Compression;
using namespace Perimortem::Memory;
using namespace Perimortem::Serialization;

// Values are the wire codes stored in IHDR. Unknown codes map to zero channels
// and are rejected before allocating pixel storage.
enum class ColorType : U8 {
  Greyscale = 0,
  Rgb = 2,
  Indexed = 3,
  GreyscaleAlpha = 4,
  Rgba = 6,
};

// Prediction applied to each row before DEFLATE. Each value matches the filter
// byte written at the start of the filtered row per the PNG specification.
enum class FilterType : U8 {
  None = 0,
  Sub = 1,
  Up = 2,
  Average = 3,
  Paeth = 4,
};

// ImageInfo stores the 13 byte IHDR payload at the beginning of its native
// record. Width and height remain in big endian storage while accessors expose
// native values. `size` excludes trailing C++ padding so chunk reads and writes
// never serialize it. A default record has zero dimensions and represents a
// header validation failure.
struct ImageInfo {
 public:
  constexpr ImageInfo() = default;
  constexpr ImageInfo(View::Matrix<Formats::Rgba8, 2> image) {
    Data::write<Data::ByteOrder::Big>(&width, image.get_extent(0));
    Data::write<Data::ByteOrder::Big>(&height, image.get_extent(1));
    bit_depth = 8;
    color_type = ColorType::Rgba;
  }

  static constexpr Count size = 13;

  constexpr auto get_width() const -> U32 {
    return Data::ensure_endian<Data::ByteOrder::Big, Data::ByteOrder::Native>(width);
  }

  constexpr auto get_height() const -> U32 {
    return Data::ensure_endian<Data::ByteOrder::Big, Data::ByteOrder::Native>(height);
  }

  constexpr auto get_bit_depth() const -> U8 { return bit_depth; }

  constexpr auto get_color_type() const -> ColorType { return color_type; }

  constexpr auto uses_standard_methods() const -> Bool {
    return compression_method == 0 && filter_method == FilterType::None && interlace_method == 0;
  }

 private:
  U32 width = 0;
  U32 height = 0;
  U8 bit_depth = 0;
  ColorType color_type = ColorType::Rgba;
  U8 compression_method = 0;
  FilterType filter_method = FilterType::None;
  U8 interlace_method = 0;
};

// Chunk retains a View of one validated PNG payload together with copied type
// and length metadata. The payload remains accessible only while the source
// stream remains accessible. A default Chunk represents parse failure.
class Chunk {
 public:
  constexpr Chunk() = default;
  constexpr Chunk(View::Bytes data, Storage::Bytes<4> type, U32 length)
      : data(data), type(type), length(length), valid(True) {}

  constexpr auto get_data() const -> View::Bytes { return data; }

  constexpr auto get_type() const -> View::Bytes { return type.get_view(); }

  constexpr auto get_length() const -> U32 { return length; }

  constexpr auto get_valid() const -> Bool { return valid; }

 private:
  View::Bytes data = View::Bytes();

  Storage::Bytes<4> type;
  U32 length = 0;
  Bool valid = False;
};

constexpr Storage::Bytes<8> png_signature = {{0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A}};

// The length, type and CRC fields each add four bytes around the payload.
constexpr Count chunk_metadata_size = 12;
constexpr Count chunk_header_size = 8;

constexpr auto number_of_color_channels(ColorType color_type) -> Count {
  switch (color_type) {
  case ColorType::Indexed:
  case ColorType::Greyscale:
    return 1;
  case ColorType::GreyscaleAlpha:
    return 2;
  case ColorType::Rgb:
    return 3;
  case ColorType::Rgba:
    return 4;
  default:
    return 0;
  }
}

constexpr auto populate_crc_table() -> Storage::Vector<U32, 256> {
  // PNG chunk CRC32 uses the reflected IEEE polynomial. Constant evaluation
  // expands each possible byte prefix so payload checks need one lookup per
  // byte instead of eight polynomial steps.
  constexpr U32 ieee_crc32_polynomial = 0xEDB88320;

  Storage::Vector<U32, 256> table;
  for (U32 table_index = 0; table_index < 256; table_index++) {
    U32 crc_value = table_index;
    for (Count bit_index = 0; bit_index < 8; bit_index++) {
      crc_value = (crc_value & 1) ? (ieee_crc32_polynomial ^ (crc_value >> 1)) : (crc_value >> 1);
    }

    table[table_index] = crc_value;
  }

  return table;
}

constexpr auto calculate_crc32(View::Bytes data) -> U32 {
  constexpr Storage::Vector<U32, 256> crc_table = populate_crc_table();

  // PNG initializes CRC32 to all ones and complements it after the final byte.
  U32 running_crc = 0xFFFFFFFF;
  for (Count byte_index = 0; byte_index < data.get_size(); byte_index++) {
    running_crc = crc_table[(running_crc ^ data[byte_index]) & 0xFF] ^ (running_crc >> 8);
  }

  return running_crc ^ 0xFFFFFFFF;
}

enum class DecodeFailure : U8 {
  TruncatedChunk,
  ChunkOverrun,
  UnknownFilter,
  ShortScanlines,
  InvalidPaletteIndex,
  UnsupportedDepth,
  UnsupportedColor,
};

// Keep the message buffer in a separate stack frame so successful chunk reads
// and scanline reconstruction do not reserve space for error text.
[[gnu::cold, clang::noinline]] static auto log_decode_failure(
    DecodeFailure failure,
    Count value,
    Count extent = 0,
    Count position = 0,
    Toolchain::Compile::SourceLocation location = Toolchain::Compile::SourceLocation::current())
    -> void {
  const auto describe = [&](Diagnostics::Message& message) {
    switch (failure) {
    case DecodeFailure::TruncatedChunk:
      message << "Png: Chunk at offset "_view << S64(value) << " truncated before header end"_view;
      break;
    case DecodeFailure::ChunkOverrun:
      message << "Png: Chunk at offset "_view << S64(value) << " with length "_view << S64(extent)
              << " extends past end of stream"_view;
      break;
    case DecodeFailure::UnknownFilter:
      message << "Png: Unknown filter type "_view << value;
      break;
    case DecodeFailure::ShortScanlines:
      message << "Png: Decompressed size "_view << value << " is smaller than required "_view
              << extent << " bytes for this image"_view;
      break;
    case DecodeFailure::InvalidPaletteIndex:
      message << "Png: Palette index "_view << value << " at pixel "_view << S64(position)
              << " exceeds palette size "_view << S64(extent);
      break;
    case DecodeFailure::UnsupportedDepth:
      message << "Png: Unsupported bit depth "_view << value << " (only 8 bit is supported)"_view;
      break;
    case DecodeFailure::UnsupportedColor:
      message << "Png: Unsupported color type "_view << value;
      break;
    }
  };

  Diagnostics::Message::write<128>(
      Diagnostics::Log::Level::Error, describe, Diagnostics::Source(location));
}

[[gnu::cold, clang::noinline]] static auto log_unexpected_header(
    View::Bytes tag,
    Toolchain::Compile::SourceLocation location = Toolchain::Compile::SourceLocation::current())
    -> void {
  const auto describe = [&](Diagnostics::Message& message) {
    message << "Png: First chunk must be \"IHDR\". header="_view << tag;
  };

  Diagnostics::Message::write<96>(
      Diagnostics::Log::Level::Error, describe, Diagnostics::Source(location));
}

#ifndef NDEBUG

[[gnu::cold, clang::noinline]] static auto log_checksum_mismatch(
    View::Bytes tag,
    Count offset,
    Toolchain::Compile::SourceLocation location = Toolchain::Compile::SourceLocation::current())
    -> void {
  const auto describe = [&](Diagnostics::Message& message) {
    message << "Png: CRC-32 mismatch for chunk '"_view << tag << "' at offset "_view << S64(offset);
  };

  Diagnostics::Message::write<96>(
      Diagnostics::Log::Level::Error, describe, Diagnostics::Source(location));
}

#endif

// The merge pass can skip CRC because it reads chunks from the same validated source.
template <Bool check_crc = True>
constexpr auto read_chunk(View::Bytes source, Count offset) -> Chunk {
  const Count remaining = source.get_size() - offset;
  if (remaining < chunk_metadata_size) [[unlikely]] {
    log_decode_failure(DecodeFailure::TruncatedChunk, offset);
    return Chunk();
  }

  U32 length;
  Data::copy(Data::cast<U8>(&length), source.get_data() + offset, sizeof(length));
  length = Data::ensure_endian<Data::ByteOrder::Big, Data::ByteOrder::Native>(length);
  if (length > remaining - chunk_metadata_size) [[unlikely]] {
    log_decode_failure(DecodeFailure::ChunkOverrun, offset, length);
    return Chunk();
  }

  Storage::Bytes<4> type(source.slice(offset + 4, 4));
  View::Bytes data = source.slice(offset + 8, length);

  // CRC32 requires another complete pass over the chunk payload. Trusted
  // release inputs skip that pass because measurements on large images showed
  // as much as 20% greater decode throughput. Debug builds retain corruption
  // detection.

#ifndef NDEBUG

  if constexpr (check_crc) {
    U32 stored_crc;
    Data::copy(
        Data::cast<U8>(&stored_crc), source.get_data() + offset + 8 + length, sizeof(stored_crc));
    stored_crc = Data::ensure_endian<Data::ByteOrder::Big, Data::ByteOrder::Native>(stored_crc);

    U32 actual_crc =
        calculate_crc32(source.slice(offset + sizeof(U32), sizeof(U32) + Count(length)));
    if (stored_crc != actual_crc) [[unlikely]] {
      log_checksum_mismatch(type.get_view(), offset);
      return Chunk();
    }
  }

#endif

  return Chunk(data, type, length);
}

constexpr auto
    write_chunk_frame(Access::Bytes buffer, Count& write_position, View::Bytes type_tag, Count size)
        -> void {
  auto output = buffer.get_data();

  Data::write<Data::ByteOrder::Big>(Data::cast<U32>(output + write_position), U32(size));
  write_position += sizeof(U32);

  Data::copy(output + write_position, type_tag.get_data(), type_tag.get_size());
  write_position += type_tag.get_size();

  // PNG checksums the type tag and payload but excludes the length field. Store
  // the resulting CRC32 in big endian order.
  const Count chunk_length = type_tag.get_size() + size;
  const U32 chunk_crc =
      calculate_crc32(View::Bytes(output[write_position - type_tag.get_size()], chunk_length));
  write_position += size;
  Data::write<Data::ByteOrder::Big>(Data::cast<U32>(output + write_position), chunk_crc);
  write_position += 4;
}

// Paeth predicts the current sample as left plus upper minus upper left, then
// returns the neighboring sample closest to that prediction. PNG uses this
// selection so encoding and reconstruction derive the same predictor without
// reading the current sample.
constexpr auto paeth_predictor(U8 left, U8 up, U8 upper_left) -> U8 {
  S16 signed_left = S16(left);
  S16 signed_up = S16(up);
  S16 signed_upper_left = S16(upper_left);
  S16 predictor = signed_left + signed_up - signed_upper_left;

  U16 score_left = Math::Scalar::magnitude<U16>(S16(predictor - signed_left));
  U16 score_up = Math::Scalar::magnitude<U16>(S16(predictor - signed_up));
  U16 score_upper_left = Math::Scalar::magnitude<U16>(S16(predictor - signed_upper_left));
  if (score_left <= score_up && score_left <= score_upper_left) {
    return left;
  }

  if (score_up <= score_upper_left) {
    return up;
  }

  return upper_left;
}

// DEFLATE commonly represents smaller residuals with fewer bits. Treating each
// byte as signed and summing its magnitude provides a cheap score without
// compressing every possible filtered row.
template <Bool first_row>
auto score_row(View::Bytes current_row, View::Bytes previous_row) -> FilterType {
  constexpr auto residual_magnitude = [](U8 residual) -> U8 {
    return Math::Scalar::magnitude<U8>(Data::bit_cast<S8>(residual));
  };

  constexpr auto filter_count = first_row ? 2 : 5;
  constexpr auto channel_count = Formats::Rgba8::get_channel_count();
  Storage::Vector<U64, filter_count> scores;

  auto current_row_data = current_row.get_data();
  auto previous_row_data = previous_row.get_data();

  // The first pixel has no left neighbor, so Sub matches None. On later rows
  // Up and Paeth use the sample above, while Average uses half its value.
  for (Count i = 0; i < channel_count; i++) {
    scores[U8(FilterType::None)] += residual_magnitude(current_row_data[i]);
    scores[U8(FilterType::Sub)] += residual_magnitude(current_row_data[i]);
    if constexpr (!first_row) {
      U8 up = previous_row_data[i];
      scores[U8(FilterType::Up)] += residual_magnitude(current_row_data[i] - up);
      scores[U8(FilterType::Average)] += residual_magnitude(current_row_data[i] - up / 2);
      scores[U8(FilterType::Paeth)] += residual_magnitude(current_row_data[i] - up);
    }
  }

  for (Count i = channel_count; i < current_row.get_size(); i++) {
    U8 left = current_row_data[i - channel_count];
    scores[U8(FilterType::None)] += residual_magnitude(current_row_data[i]);
    scores[U8(FilterType::Sub)] += residual_magnitude(current_row_data[i] - left);
    if constexpr (!first_row) {
      U8 up = previous_row_data[i];
      U8 upper_left = previous_row_data[i - channel_count];
      scores[U8(FilterType::Up)] += residual_magnitude(current_row_data[i] - up);
      scores[U8(FilterType::Average)] +=
          residual_magnitude(current_row_data[i] - (U16(left) + U16(up)) / 2);
      scores[U8(FilterType::Paeth)] +=
          residual_magnitude(current_row_data[i] - paeth_predictor(left, up, upper_left));
    }
  }

  return FilterType(Algorithm::Search::min(View::Vector<U64>(scores)));
}

// Encodes one unfiltered RGBA row into PNG residual bytes. All three ranges
// have the same extent. `previous_row` contains the unfiltered row above when
// the filter uses upper samples. The first row supplies a valid placeholder.
constexpr auto apply_row_filter(
    FilterType filter_type,
    Access::Bytes output_row,
    View::Bytes current_row,
    View::Bytes previous_row) -> void {
  constexpr auto channel_count = Formats::Rgba8::get_channel_count();
  Count size = current_row.get_size();

  auto output_row_data = output_row.get_data();
  auto current_row_data = current_row.get_data();
  auto previous_row_data = previous_row.get_data();

#ifndef NDEBUG

  // Reject mismatched rows before the raw pointer loop so each sample can use
  // the shared extent without repeating bounds checks.
  const Count output_size = output_row.get_size();
  const Count previous_size = previous_row.get_size();
  if (output_size != size || previous_size != size) [[unlikely]] {
    Diagnostics::Log::fatal("PNG: apply_filter_row was called with one or more invalid rows."_view);
    return;
  }

#endif

  // The first pixel has no left sample. PNG substitutes zero there, while Up,
  // Average, and Paeth can still use the sample above.
  switch (filter_type) {
  case FilterType::Sub:
    Data::copy(output_row_data, current_row_data, channel_count);
    break;
  case FilterType::Up:
    for (Count i = 0; i < channel_count; i++) {
      output_row_data[i] = U8(current_row_data[i] - previous_row_data[i]);
    }

    break;
  case FilterType::Average:
    for (Count i = 0; i < channel_count; i++) {
      output_row_data[i] = current_row_data[i] - U8(previous_row_data[i]) / 2;
    }

    break;
  case FilterType::Paeth:
    for (Count i = 0; i < channel_count; i++) {
      output_row_data[i] = U8(current_row_data[i] - paeth_predictor(0, previous_row_data[i], 0));
    }

    break;

    // `score_row` produces only declared filters. Keep other enum
    // representations deterministic by treating them as None.
  case FilterType::None:
  default:
    Data::copy(output_row_data, current_row_data, size);
    return;
  }

  switch (filter_type) {
  case FilterType::Sub:
    for (Count i = channel_count; i < size; i++) {
      U8 left = current_row_data[i - channel_count];
      output_row_data[i] = U8(current_row_data[i] - left);
    }

    break;
  case FilterType::Up:
    for (Count i = channel_count; i < size; i++) {
      output_row_data[i] = U8(current_row_data[i] - previous_row_data[i]);
    }

    break;
  case FilterType::Average:
    for (Count i = channel_count; i < size; i++) {
      U8 left = current_row_data[i - channel_count];
      U8 up = previous_row_data[i];
      output_row_data[i] = U8(current_row_data[i] - U8((U32(left) + U32(up)) / 2));
    }

    break;
  case FilterType::Paeth:
    for (Count i = channel_count; i < size; i++) {
      U8 left = current_row_data[i - channel_count];
      U8 up = previous_row_data[i];
      U8 upper_left = previous_row_data[i - channel_count];
      output_row_data[i] = U8(current_row_data[i] - paeth_predictor(left, up, upper_left));
    }

    break;

  case FilterType::None:
  default:
    Data::copy(output_row_data, current_row_data, size);
  }
}

// Scores the available PNG filters and writes the residual with the lowest score for each row.
constexpr auto apply_adaptive_filtering(View::Matrix<Formats::Rgba8, 2> image) -> Thread::Bytes {
  const auto row_stride = Count(image.get_extent(0)) * Formats::Rgba8::get_byte_count();
  const auto output_size = Count(image.get_extent(1)) * (1 + row_stride);
  const auto raw_bytes = Data::cast<U8>(image.get_values().get_data());

  Thread::Bytes output(output_size);
  output.forgetful_resize(output_size);

  auto* output_data = output.get_access().get_data();

  // The first row specialization scores only None and Sub and never reads its
  // second View. Passing `current_row` supplies a valid placeholder without a
  // separate empty View path.
  View::Bytes current_row(raw_bytes[0], row_stride);
  FilterType best_filter = score_row<True>(current_row, current_row);

  apply_row_filter(
      best_filter, output.get_access().slice(1, row_stride), View::Bytes(raw_bytes[0], row_stride),
      View::Bytes(raw_bytes[0], row_stride));

  output_data[0] = U8(best_filter);

  for (Count row = 1; row < image.get_extent(1); row++) {
    View::Bytes previous_row = current_row;
    current_row = View::Bytes(raw_bytes[row * row_stride], row_stride);

    // Score before writing so only the selected residual reaches output instead
    // of materializing all five candidate rows.
    const auto best_filter = score_row<False>(current_row, previous_row);
    Access::Bytes output_row = output.get_access().slice(row * (1 + row_stride) + 1, row_stride);
    apply_row_filter(best_filter, output_row, current_row, previous_row);

    output_data[row * (1 + row_stride)] = U8(best_filter);
  }

  return output;
}

// Reconstructs one filtered row. PNG defines unavailable samples above the
// first row as zero, so `first_row` compiles away every `previous_row` access.
// Following rows always receive the preceding reconstructed output.
//
// Raw pointers keep bounds work outside this decoder hot loop. The caller
// validates the complete filtered and output extents before entering it.
template <Bool first_row, Count pixel_size>
auto reconstruct_row(
    FilterType filter_type,
    const U8* filtered_row,
    U8* output_row,
    const U8* previous_row,
    Count stride,
    Count source_pixel_size) -> Bool {
  const Count bytes_per_pixel = pixel_size == 0 ? source_pixel_size : pixel_size;
  switch (filter_type) {
  case FilterType::None:
    Data::copy(output_row, filtered_row, stride);
    break;

  case FilterType::Sub:
    Data::copy(output_row, filtered_row, bytes_per_pixel);
    for (Count i = bytes_per_pixel; i < stride; i++) {
      output_row[i] = filtered_row[i] + output_row[i - bytes_per_pixel];
    }

    break;

  case FilterType::Up:

    // The first row's saturated previous values make a direct copy exact.
    if constexpr (first_row) {
      Data::copy(output_row, filtered_row, stride);
    } else {
      for (Count i = 0; i < stride; i++) {
        output_row[i] = filtered_row[i] + previous_row[i];
      }
    }

    break;

  case FilterType::Average:
    if constexpr (first_row) {
      Data::copy(output_row, filtered_row, bytes_per_pixel);
      for (Count i = bytes_per_pixel; i < stride; i++) {
        output_row[i] = filtered_row[i] + U8(U32(output_row[i - bytes_per_pixel]) / 2);
      }
    } else {
      for (Count i = 0; i < bytes_per_pixel; i++) {
        output_row[i] = filtered_row[i] + U8(U32(previous_row[i]) / 2);
      }

      for (Count i = bytes_per_pixel; i < stride; i++) {
        output_row[i] =
            filtered_row[i] + U8((U32(output_row[i - bytes_per_pixel]) + U32(previous_row[i])) / 2);
      }
    }

    break;

  case FilterType::Paeth:

    // PNG substitutes zero for unavailable upper samples. Paeth therefore
    // becomes Sub on the first row. On later rows the first pixel has no left
    // sample, so its predictor becomes the upper sample.
    if constexpr (first_row) {
      Data::copy(output_row, filtered_row, bytes_per_pixel);
      for (Count i = bytes_per_pixel; i < stride; i++) {
        output_row[i] = filtered_row[i] + output_row[i - bytes_per_pixel];
      }
    } else {
      for (Count i = 0; i < bytes_per_pixel; i++) {
        output_row[i] = filtered_row[i] + previous_row[i];
      }

      for (Count i = bytes_per_pixel; i < stride; i++) {
        output_row[i] = filtered_row[i] + paeth_predictor(
                                              output_row[i - bytes_per_pixel], previous_row[i],
                                              previous_row[i - bytes_per_pixel]);
      }
    }

    break;

  default:
    log_decode_failure(DecodeFailure::UnknownFilter, U32(filter_type));
    return False;
  }

  return True;
}

template <Count pixel_size = 0>
constexpr auto reconstruct_filter(
    View::Bytes filtered_rows,
    Count width,
    Count height,
    Count bytes_per_pixel,
    Access::Bytes output) -> Bool {
  const Count stride = width * bytes_per_pixel;
  const Count row_bytes = 1 + stride;
  const auto filtered_row_data = filtered_rows.get_data();
  auto output_pixels = output.get_data();

  // The first row specialization never reads its null `previous_row` argument.
  FilterType filter_type = FilterType(filtered_row_data[0]);
  if (!reconstruct_row<True, pixel_size>(
          filter_type, filtered_row_data + 1, output_pixels, nullptr, stride, bytes_per_pixel))
      [[unlikely]] {
    return False;
  }

  // Later rows pass the preceding output directly, so their specialization also
  // needs no runtime null check.
  for (Count row = 1; row < height; row++) {
    FilterType filter_type = FilterType(filtered_row_data[row * row_bytes]);
    const U8* filtered_row = filtered_row_data + row * row_bytes + 1;
    U8* output_row = output_pixels + row * stride;
    const U8* previous_row = output_row - stride;
    if (!reconstruct_row<False, pixel_size>(
            filter_type, filtered_row, output_row, previous_row, stride, bytes_per_pixel))
        [[unlikely]] {
      return False;
    }
  }

  return True;
}

constexpr auto convert_to_pixels(
    View::Bytes raw_pixels,
    Count width,
    Count height,
    ColorType color_type,
    View::Bytes palette,
    Thread::Vector<Formats::Rgba8>& output) -> Bool {
  Count source_channels = number_of_color_channels(color_type);
  if (source_channels == 0) [[unlikely]] {
    return False;
  }

  Count pixel_count = width * height;
  output.resize(pixel_count);

  auto data = raw_pixels.get_data();
  auto output_data = output.get_access().get_data();
  for (Count pixel_index = 0; pixel_index < pixel_count; pixel_index++) {
    Count source_offset = pixel_index * source_channels;
    switch (color_type) {
    case ColorType::Greyscale:
      output_data[pixel_index] = Formats::Rgba8::from_grey(data[source_offset]);
      break;
    case ColorType::GreyscaleAlpha:
      output_data[pixel_index] =
          Formats::Rgba8::from_grey_alpha(data[source_offset], data[source_offset + 1]);
      break;
    case ColorType::Rgb:
      output_data[pixel_index] = Formats::Rgba8::from_rgb(
          data[source_offset + 0], data[source_offset + 1], data[source_offset + 2]);
      break;
    case ColorType::Indexed: {
      U8 palette_index = data[source_offset];
      Count palette_offset = Count(palette_index) * 3;

      // Each indexed color consumes three PLTE bytes. Reject an index whose RGB
      // triple is not completely present.
      if (palette_offset + 3 > palette.get_size()) [[unlikely]] {
        log_decode_failure(
            DecodeFailure::InvalidPaletteIndex, palette_index, palette.get_size() / 3, pixel_index);
        return False;
      }

      output_data[pixel_index] = Formats::Rgba8::from_rgb(
          palette[palette_offset + 0], palette[palette_offset + 1], palette[palette_offset + 2]);
      break;
    }

      // `process_data` reconstructs RGBA directly into final pixel storage, so
      // conversion deliberately excludes that layout.
    case ColorType::Rgba:
    default:
      return False;
    }
  }

  return True;
}

constexpr auto read_header(const View::Bytes source) -> ImageInfo {
  // Require the signature and complete IHDR chunk before taking any source
  // slices. This bound includes the chunk length, type, payload, and CRC32.
  constexpr Count required_size = png_signature.get_size() + chunk_metadata_size + ImageInfo::size;
  if (source.get_size() < required_size) [[unlikely]] {
    return ImageInfo();
  }

  if (source.slice(0, png_signature.get_size()) != png_signature.get_view()) [[unlikely]] {
    Diagnostics::Log::error("Png: Invalid file signature"_view);
    return ImageInfo();
  }

  // PNG requires IHDR to be the first chunk. Reading any other payload as
  // ImageInfo would assign dimensions and encoding from unrelated bytes.
  constexpr auto header_tag = "IHDR"_view;
  constexpr Count header_offset = png_signature.get_size();
  const auto chunk_tag = source.slice(header_offset + sizeof(U32), header_tag.get_size());
  if (chunk_tag != header_tag) [[unlikely]] {
    log_unexpected_header(chunk_tag);
    return ImageInfo();
  }

  const U32 length = Data::read<Data::ByteOrder::Big, U32>(source.get_data() + header_offset);
  if (length != ImageInfo::size) [[unlikely]] {
    Diagnostics::Log::error("Png: IHDR must contain 13 bytes"_view);
    return ImageInfo();
  }

  // The wire header can start at any byte address. Copy its 13 bytes into
  // aligned storage without reading the native structure's trailing padding.
  ImageInfo image_info;
  Data::copy(
      Data::cast<U8>(&image_info), source.get_data() + header_offset + chunk_header_size,
      ImageInfo::size);

  // Rgba8 output supports only 8 bit samples. Other PNG depths require separate
  // unpacking and scaling before conversion.
  if (image_info.get_bit_depth() != Formats::Rgba8::get_bit_depth()) [[unlikely]] {
    log_decode_failure(DecodeFailure::UnsupportedDepth, image_info.get_bit_depth());
    return ImageInfo();
  }

  const ColorType color_type = image_info.get_color_type();
  if (number_of_color_channels(color_type) == 0) [[unlikely]] {
    log_decode_failure(DecodeFailure::UnsupportedColor, U32(color_type));
    return ImageInfo();
  }

  if (!image_info.uses_standard_methods()) [[unlikely]] {
    Diagnostics::Log::error(
        "Png: Non-standard compression, filter, or interlace method in IHDR"_view);
    return ImageInfo();
  }

  return image_info;
}

constexpr auto get_scanline_size(const ImageInfo info) -> Count {
  // Both pixel extents are U32, so their product fits in Count. The filtered
  // stream also carries one control byte per row, so its byte extent needs a
  // separate check before allocating the destination.
  const Count pixel_count = Count(info.get_width()) * info.get_height();
  const Count bytes_per_pixel = number_of_color_channels(info.get_color_type());
  constexpr Count max_bytes = CppSize(-1);
  const Count height = info.get_height();

  if (bytes_per_pixel == 0 || pixel_count > max_bytes / sizeof(Formats::Rgba8) ||
      pixel_count > (max_bytes - height) / bytes_per_pixel) [[unlikely]] {
    Diagnostics::Log::error("Png: Decoded extent exceeds address space"_view);
    return 0;
  }

  const Count scanline_size = pixel_count * bytes_per_pixel + height;
  if (pixel_count > Allocator::largest_block_size / sizeof(Formats::Rgba8) ||
      scanline_size > Allocator::largest_block_size) [[unlikely]] {
    Diagnostics::Log::error("Png: Decoded extent exceeds allocator limit"_view);
    return 0;
  }

  return scanline_size;
}

constexpr auto
    process_data(const ImageInfo info, Count scanline_size, View::Bytes source, View::Bytes palette)
        -> Storage::Option<Matrix<Formats::Rgba8>> {
  const Math::Domain<2> domain(Math::Size<U32, 2>({{info.get_width(), info.get_height()}}));
  const Count pixel_count = Count(info.get_width()) * info.get_height();
  const Count bytes_per_pixel = number_of_color_channels(info.get_color_type());

  if (!Zlib::validate_header(source)) [[unlikely]] {
    return Storage::Option<Matrix<Formats::Rgba8>>();
  }

  Thread::Bytes scanlines;
  scanlines.forgetful_resize(scanline_size);

  // Debug validates both the PNG chunk CRC and the zlib Adler32 trailer.
  // Release omits both full payload checksum passes to preserve decode
  // throughput.

#ifndef NDEBUG

  constexpr Bool checksum_required = True;

#else

  constexpr Bool checksum_required = False;

#endif

  const auto check_size = [&](Count written) {
    if (written < scanline_size) [[unlikely]] {
      log_decode_failure(DecodeFailure::ShortScanlines, written, scanline_size);
      return False;
    }

    return True;
  };

  const auto reject_rows = [] { return False; };

  const auto inflated = Inflation::inflate(source, scanlines.get_access(), checksum_required);
  if (!inflated.visit(check_size, reject_rows)) [[unlikely]] {
    return Storage::Option<Matrix<Formats::Rgba8>>();
  }

  const auto filtered_rows = scanlines.get_view();
  Thread::Vector<Formats::Rgba8> pixels;

  // PNG RGBA samples match the four byte Rgba8 layout, so reconstruction can
  // write final pixel storage without an intermediate conversion buffer. A
  // fixed pixel width lets the compiler schedule the four channel recurrences
  // independently for filters such as Average and Paeth.
  if (info.get_color_type() == ColorType::Rgba) {
    pixels.resize(pixel_count);
    if (!reconstruct_filter<sizeof(Formats::Rgba8)>(
            filtered_rows, info.get_width(), info.get_height(), bytes_per_pixel,
            Access::Bytes(
                Data::cast<U8>(pixels.get_access().get_data())[0],
                pixels.get_size() * sizeof(Formats::Rgba8)))) [[unlikely]] {
      Diagnostics::Log::error(
          "Png: Filter reconstruction failed. Decompressed data may be truncated"_view);
      return Storage::Option<Matrix<Formats::Rgba8>>();
    }

  } else {
    // Other channel layouts need an intermediate byte buffer before conversion
    // can fill the Rgba8 vector.
    Thread::Bytes raw_pixels = Thread::Bytes();

    raw_pixels.forgetful_resize(pixel_count * bytes_per_pixel);
    if (!reconstruct_filter(
            filtered_rows, info.get_width(), info.get_height(), bytes_per_pixel,
            raw_pixels.get_access())) [[unlikely]] {
      Diagnostics::Log::error(
          "Png: Filter reconstruction failed. Decompressed data may be truncated"_view);
      return Storage::Option<Matrix<Formats::Rgba8>>();
    }

    if (!convert_to_pixels(
            raw_pixels.get_view(), info.get_width(), info.get_height(), info.get_color_type(),
            palette, pixels)) [[unlikely]] {
      Diagnostics::Log::error("Png: Rgba8 conversion failed"_view);
      return Storage::Option<Matrix<Formats::Rgba8>>();
    }
  }

  auto value_visitor =
      [](Matrix<Formats::Rgba8>& matrix) -> Storage::Option<Matrix<Formats::Rgba8>> {
    return Data::take(matrix);
  };

  auto error_visitor =
      [](Matrix<Formats::Rgba8>::Failure) -> Storage::Option<Matrix<Formats::Rgba8>> {
    Diagnostics::Log::error("Png: Decoded pixel count does not match dimensions"_view);
    return {};
  };

  return Matrix<Formats::Rgba8>::project(domain, Data::take(pixels))
      .visit(value_visitor, error_visitor);
}

// Inflation needs contiguous input. The chunk scan measures the total payload and checks CRCs
// in Debug, so this pass can allocate once and copy each payload in order.
[[clang::noinline]] static auto process_split_data(
    const ImageInfo info,
    Count scanline_size,
    View::Bytes chunks,
    Count binary_size,
    View::Bytes palette) -> Storage::Option<Matrix<Formats::Rgba8>> {
  Thread::Bytes merged_data;
  merged_data.forgetful_resize(binary_size);

  auto output = merged_data.get_access();
  Count written = 0;
  for (Count offset = 0; offset < chunks.get_size();) {
    const auto chunk = read_chunk<False>(chunks, offset);
    if (chunk.get_type() == "IDAT"_view) {
      const auto data = chunk.get_data();
      Data::copy(output.get_data() + written, data.get_data(), data.get_size());
      written += data.get_size();
    }

    offset += chunk_metadata_size + chunk.get_length();
  }

  return process_data(info, scanline_size, merged_data.get_view(), palette);
}

auto Formats::Png::decode(const View::Bytes source) -> Matrix<Formats::Rgba8> {
  // `read_header` uses zero dimensions as its failure state. PNG also forbids
  // an empty dimension, so both cases produce the same empty result.
  ImageInfo info = read_header(source);
  const Count width = info.get_width();
  const Count height = info.get_height();
  if (width == 0 || height == 0) [[unlikely]] {
    return Matrix<Formats::Rgba8>();
  }

  const Count scanline_size = get_scanline_size(info);
  if (scanline_size == 0) [[unlikely]] {
    return Matrix<Formats::Rgba8>();
  }

  View::Bytes binary_data;
  View::Bytes palette;
  Count binary_size = 0;
  Count first_data_offset = 0;

  Count chunk_offset = png_signature.get_size();
  while (chunk_offset < source.get_size()) {
    Chunk chunk = read_chunk(source, chunk_offset);
    if (!chunk.get_valid()) [[unlikely]] {
      return Matrix<Formats::Rgba8>();
    }

    if (chunk.get_type() == "IEND"_view) {
      break;
    }

    if (chunk.get_type() == "IDAT"_view) {
      const auto data = chunk.get_data();
      if (data.get_size() > Allocator::largest_block_size - binary_size) [[unlikely]] {
        Diagnostics::Log::error("Png: Compressed data exceeds allocator limit"_view);
        return Matrix<Formats::Rgba8>();
      }

      if (binary_size == 0) {
        binary_data = data;
        first_data_offset = chunk_offset;
      }

      binary_size += data.get_size();
    } else if (chunk.get_type() == "PLTE"_view) {
      palette = chunk.get_data();
    }

    chunk_offset += chunk_metadata_size + chunk.get_length();
  }

  if (binary_data.is_empty()) [[unlikely]] {
    Diagnostics::Log::error("Png: No IDAT chunk found or chunk was empty"_view);
    return Matrix<Formats::Rgba8>();
  }

  auto value_visitor = [](Matrix<Formats::Rgba8>& image) { return Data::take(image); };

  auto none_visitor = [] { return Matrix<Formats::Rgba8>(); };

  if (binary_size != binary_data.get_size()) {
    const auto chunks = source.slice(first_data_offset, chunk_offset - first_data_offset);
    return process_split_data(info, scanline_size, chunks, binary_size, palette)
        .visit(value_visitor, none_visitor);
  }

  return process_data(info, scanline_size, binary_data, palette).visit(value_visitor, none_visitor);
}

auto Formats::Png::encode(View::Matrix<Formats::Rgba8, 2> image) -> Thread::Bytes {
  View::Vector<Formats::Rgba8> pixels = image.get_values();

  // PNG requires at least one scanline, and adaptive filtering reads row zero.
  // An empty View therefore has no encodable representation here.
  if (pixels.is_empty()) [[unlikely]] {
    return Thread::Bytes();
  }

  // Each filtered row contains `row_stride` sample bytes plus one control byte.
  // Each row and the complete filtered image must fit in one allocator block.
  const Count row_stride = Count(image.get_extent(0)) * sizeof(Formats::Rgba8);
  constexpr Count max_bytes = Allocator::largest_block_size;

  const Count height = image.get_extent(1);

  if (row_stride >= max_bytes || height > max_bytes / (row_stride + 1)) {
    return Thread::Bytes();
  }

  constexpr Count framing_size =
      png_signature.get_size() + ImageInfo::size + chunk_metadata_size * 3;
  constexpr Count payload_offset =
      png_signature.get_size() + ImageInfo::size + chunk_metadata_size + chunk_header_size;
  constexpr Count payload_limit = Math::Scalar::min(Count(U32(-1)), max_bytes - framing_size);
  const auto encode = [&](Count bound) -> Thread::Bytes {
    const Count capacity = Math::Scalar::min(bound, payload_limit);
    const auto filtered_rows = apply_adaptive_filtering(image);
    Thread::Bytes output;
    output.forgetful_resize(framing_size + capacity);

    auto data = output.get_access();
    auto payload = data.slice(payload_offset, capacity);
    const auto compressed = Deflate::deflate(filtered_rows.get_view(), payload);
    const auto finish = [&](Count size) -> Thread::Bytes {
      ImageInfo header(image);
      Data::copy(data.get_data(), png_signature.get_view().get_data(), png_signature.get_size());

      Count write_position = png_signature.get_size();
      Data::copy(
          data.get_data() + write_position + chunk_header_size, Data::cast<U8>(&header),
          ImageInfo::size);
      write_chunk_frame(data, write_position, "IHDR"_view, ImageInfo::size);
      write_chunk_frame(data, write_position, "IDAT"_view, size);
      write_chunk_frame(data, write_position, "IEND"_view, 0);

      output.resize(write_position);
      return Data::take(output);
    };

    const auto reject = [] { return Thread::Bytes(); };

    return compressed.visit(finish, reject);
  };

  const auto reject = [] { return Thread::Bytes(); };

  return Deflate::get_bound(height * (row_stride + 1)).visit(encode, reject);
}
