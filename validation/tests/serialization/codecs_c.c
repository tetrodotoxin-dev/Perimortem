// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "validation/tests/serialization/codecs_c.h"

#include "perimortem/serialization/abi/encodings/base64.h"
#include "perimortem/serialization/abi/encodings/utf8.h"
#include "perimortem/serialization/abi/formats/json.h"
#include "perimortem/serialization/abi/formats/png.h"
#include "perimortem/serialization/abi/formats/uuid.h"
#include "perimortem/serialization/abi/formats/version.h"
#include "perimortem/serialization/abi/stream/binary.h"
#include "perimortem/serialization/abi/stream/textual.h"

static U32 check_base64(perimortem_arena* arena) {
  const U8 data[] = {0, 255};

  const U8 padded[] = "AP8=";
  const perimortem_view_bytes source = {data, sizeof(data)};

  const perimortem_view_bytes expected = {padded, sizeof(padded) - 1};

  const perimortem_option_view_bytes encoded = perimortem_base64_encode(arena, source);
  const perimortem_view_bytes text = {encoded.data, encoded.size};

  const U8 padded_match = encoded.data ? perimortem_view_bytes_equal(text, expected) : 0;
  if (!padded_match) {
    return __LINE__;
  }

  const perimortem_option_view_bytes decoded = perimortem_base64_decode(arena, text);
  const perimortem_view_bytes bytes = {decoded.data, decoded.size};

  const U8 decoded_match = decoded.data ? perimortem_view_bytes_equal(bytes, source) : 0;
  if (!decoded_match) {
    return __LINE__;
  }

  const U8 noncanonical[] = "AP9=";
  const perimortem_view_bytes malformed = {noncanonical, sizeof(noncanonical) - 1};

  const perimortem_view_bytes oversized = {padded, (U64)1 << 63};

  const perimortem_view_bytes empty = {0};

  const perimortem_option_view_bytes rejected = perimortem_base64_decode(arena, malformed);
  const perimortem_option_view_bytes rejected_size = perimortem_base64_decode(arena, oversized);
  const perimortem_option_view_bytes empty_decoded = perimortem_base64_decode(arena, empty);
  const perimortem_option_view_bytes empty_encoded = perimortem_base64_encode(arena, empty);
  if (rejected.data || rejected_size.data || !empty_decoded.data || empty_decoded.size ||
      !empty_encoded.data || empty_encoded.size) {
    return __LINE__;
  }

  return 0;
}

U32 perimortem_validation_base64(void) {
  perimortem_arena* arena = perimortem_arena_create();
  const U32 result = check_base64(arena);
  perimortem_arena_destroy(arena);
  return result;
}

static U32 check_utf16(perimortem_view_vector_u16 words, perimortem_view_bytes expected) {
  U8 bytes[16] = {0};

  const perimortem_access_bytes destination = {bytes, sizeof(bytes)};

  const perimortem_option_count size = perimortem_utf8_size(words);
  const perimortem_utf8_result text = perimortem_utf8_from_utf16(words, destination);
  if (size != expected.size || text.kind != PERIMORTEM_UTF8_VALUE || text.value.data != bytes) {
    return __LINE__;
  }

  if (!perimortem_view_bytes_equal(text.value, expected)) {
    return __LINE__;
  }

  const U16 unpaired[] = {0xD83D};

  const perimortem_view_vector_u16 invalid = {unpaired, 1};

  const perimortem_access_bytes short_destination = {bytes, 1};

  bytes[0] = 0xFF;

  const perimortem_option_count invalid_size = perimortem_utf8_size(invalid);
  const perimortem_utf8_result malformed = perimortem_utf8_from_utf16(invalid, destination);
  const perimortem_utf8_result refused = perimortem_utf8_from_utf16(words, short_destination);
  if (invalid_size != PERIMORTEM_OPTION_COUNT_NONE || malformed.kind != PERIMORTEM_UTF8_ERROR ||
      malformed.error != PERIMORTEM_UTF8_INVALID_UTF16 || refused.kind != PERIMORTEM_UTF8_ERROR ||
      refused.error != PERIMORTEM_UTF8_INSUFFICIENT_CAPACITY || bytes[0] != 0xFF) {
    return __LINE__;
  }

  const perimortem_view_vector_u16 oversized = {words.data, (U64)1 << 63};

  const perimortem_access_bytes oversized_destination = {bytes, (U64)1 << 63};

  const perimortem_option_count oversized_size = perimortem_utf8_size(oversized);
  const perimortem_utf8_result rejected_source = perimortem_utf8_from_utf16(oversized, destination);
  const perimortem_utf8_result rejected_destination =
      perimortem_utf8_from_utf16(words, oversized_destination);
  if (oversized_size != PERIMORTEM_OPTION_COUNT_NONE ||
      rejected_source.kind != PERIMORTEM_UTF8_ERROR ||
      rejected_source.error != PERIMORTEM_UTF8_INVALID_UTF16 ||
      rejected_destination.kind != PERIMORTEM_UTF8_ERROR ||
      rejected_destination.error != PERIMORTEM_UTF8_INSUFFICIENT_CAPACITY || bytes[0] != 0xFF) {
    return __LINE__;
  }

  return 0;
}

static U32 check_utf8(perimortem_arena* arena) {
  const U8 text[] = "A\0¢🐡";
  const U8 expected_bytes[] = {0x41, 0, 0xC2, 0xA2, 0xF0, 0x9F, 0x90, 0xA1};

  const perimortem_view_bytes input = {text, sizeof(text) - 1};

  const perimortem_view_bytes expected = {expected_bytes, sizeof(expected_bytes)};

  const perimortem_option_view_bytes validated = perimortem_utf8_decode(input);
  const perimortem_option_count scalars = perimortem_utf8_get_size(input);
  const perimortem_view_vector_u16 words = perimortem_utf8_to_utf16(arena, input);
  if (validated.data != text || validated.size != expected.size || scalars != 4 || !words.data ||
      words.size != 5 || words.data[0] != 0x41 || words.data[1] != 0 || words.data[2] != 0xA2 ||
      words.data[3] != 0xD83D || words.data[4] != 0xDC21 || words.data[5] != 0) {
    return __LINE__;
  }

  const U8 overlong[] = {0xC0, 0x80};

  const perimortem_view_bytes malformed = {overlong, sizeof(overlong)};

  const perimortem_view_bytes empty = {0};

  const perimortem_option_view_bytes rejected = perimortem_utf8_decode(malformed);
  const perimortem_option_count rejected_size = perimortem_utf8_get_size(malformed);
  const perimortem_view_vector_u16 absent = perimortem_utf8_to_utf16(arena, malformed);
  const perimortem_option_view_bytes empty_text = perimortem_utf8_decode(empty);
  const perimortem_view_vector_u16 empty_words = perimortem_utf8_to_utf16(arena, empty);
  if (rejected.data || rejected_size != PERIMORTEM_OPTION_COUNT_NONE || absent.data ||
      absent.size != 1 || !empty_text.data || empty_text.size || empty_words.data ||
      empty_words.size) {
    return __LINE__;
  }

  const perimortem_view_bytes oversized = {text, (U64)1 << 63};

  const perimortem_option_view_bytes oversized_text = perimortem_utf8_decode(oversized);
  const perimortem_option_count oversized_size = perimortem_utf8_get_size(oversized);
  const perimortem_view_vector_u16 oversized_words = perimortem_utf8_to_utf16(arena, oversized);
  if (oversized_text.data || oversized_size != PERIMORTEM_OPTION_COUNT_NONE ||
      oversized_words.data || oversized_words.size != 1) {
    return __LINE__;
  }

  return check_utf16(words, expected);
}

U32 perimortem_validation_utf8(void) {
  perimortem_arena* arena = perimortem_arena_create();
  const U32 result = check_utf8(arena);
  perimortem_arena_destroy(arena);
  return result;
}

static U32 check_uuid_near_misses(void) {
  const perimortem_compact_uuid_string truncated = {"cb8c03d8-2b01-4a39-b31d-2c6805e6"};

  const perimortem_hyphenated_uuid_string padded = {"cb8c03d82b014a39b31d2c6805e6503c0000"};

  const U8 hyphenated[] = "cb8c03d8-2b01-4a39-b31d-2c6805e6503c";
  const perimortem_view_bytes inputs[] = {
    {padded.data, 31},
    {padded.data, 33},
    {hyphenated, 35},
    {hyphenated, sizeof(hyphenated)},
    {truncated.data, sizeof(truncated.data)},
    {padded.data, sizeof(padded.data)},
  };

  perimortem_uuid result = {7, 11};

  for (Count index = 0; index < sizeof(inputs) / sizeof(inputs[0]); ++index) {
    const U8 valid = perimortem_uuid_text_is_valid(inputs[index]);
    const U8 parsed = perimortem_uuid_deserialize(inputs[index], &result);
    if (valid || parsed || result.high != 7 || result.low != 11) {
      return __LINE__;
    }
  }

  const U8 compact = perimortem_uuid_deserialize_compact(&truncated, &result);
  if (compact || result.high != 7 || result.low != 11) {
    return __LINE__;
  }

  const U8 dashed = perimortem_uuid_deserialize_hyphenated(&padded, &result);
  if (dashed || result.high != 7 || result.low != 11) {
    return __LINE__;
  }

  return 0;
}

U32 perimortem_validation_uuid_text(void) {
  static_assert(sizeof(perimortem_compact_uuid_string) == 32);
  static_assert(sizeof(perimortem_hyphenated_uuid_string) == 36);

  const perimortem_compact_uuid_string uppercase = {"CB8C03D82B014A39B31D2C6805E6503C"};

  const U8 lowercase[] = "cb8c03d8-2b01-4a39-b31d-2c6805e6503c";
  const perimortem_view_bytes input = {uppercase.data, sizeof(uppercase.data)};

  const perimortem_view_bytes expected = {lowercase, sizeof(lowercase) - 1};

  perimortem_uuid compact = {0};

  perimortem_uuid uuid = {0};

  const U8 valid = perimortem_uuid_deserialize(input, &uuid);
  const U8 valid_compact = perimortem_uuid_deserialize_compact(&uppercase, &compact);
  if (!valid || !valid_compact || uuid.high != 0xcb8c03d82b014a39ULL ||
      uuid.low != 0xb31d2c6805e6503cULL || compact.high != uuid.high || compact.low != uuid.low) {
    return __LINE__;
  }

  U8 output[37] = {[36] = 0xFF};

  const perimortem_access_bytes destination = {output, sizeof(output)};

  const perimortem_option_view_bytes serialized = perimortem_uuid_serialize(uuid, destination);
  const perimortem_view_bytes text = {serialized.data, serialized.size};

  const U8 serialized_match = serialized.data ? perimortem_view_bytes_equal(text, expected) : 0;
  if (serialized.data != output || output[36] != 0xFF || !serialized_match) {
    return __LINE__;
  }

  const perimortem_hyphenated_uuid_string hyphenated = perimortem_uuid_serialize_hyphenated(uuid);
  const perimortem_view_bytes fixed_text = {hyphenated.data, sizeof(hyphenated.data)};

  perimortem_uuid parsed = {0};

  const U8 parsed_hyphenated = perimortem_uuid_deserialize_hyphenated(&hyphenated, &parsed);
  const U8 fixed_match = perimortem_view_bytes_equal(fixed_text, expected);
  if (!parsed_hyphenated || !fixed_match || parsed.high != uuid.high || parsed.low != uuid.low) {
    return __LINE__;
  }

  perimortem_hyphenated_uuid_string zero = {"00000000-0000-0000-0000-000000000000"};

  const U8 parsed_zero = perimortem_uuid_deserialize_hyphenated(&zero, &uuid);
  if (!parsed_zero || uuid.high || uuid.low) {
    return __LINE__;
  }

  output[0] = '?';
  uuid.high = 7;

  const perimortem_view_bytes malformed = {output, 36};

  const perimortem_access_bytes short_destination = {output, 35};

  const U8 lexical = perimortem_uuid_text_is_valid(malformed);
  const U8 parsed_invalid = perimortem_uuid_deserialize(malformed, &uuid);
  const perimortem_option_view_bytes refused = perimortem_uuid_serialize(uuid, short_destination);
  zero.data[8] = '0';

  const U8 parsed_invalid_fixed = perimortem_uuid_deserialize_hyphenated(&zero, &uuid);
  if (lexical || parsed_invalid || parsed_invalid_fixed || refused.data || uuid.high != 7 ||
      output[0] != '?') {
    return __LINE__;
  }

  return check_uuid_near_misses();
}

U32 perimortem_validation_version(void) {
  static_assert(sizeof(perimortem_version) == 6);
  static_assert(sizeof(perimortem_option_version) == 8);

  const perimortem_view_bytes zero_text = {(const U8*)"0.0.0", 5};

  const perimortem_view_bytes release_text = {(const U8*)"0.10.2", 6};

  const perimortem_view_bytes suffix = {(const U8*)"0.10.2-rc", 9};

  const perimortem_view_bytes metadata = {(const U8*)"0.10.2+dev", 10};

  const perimortem_option_version zero = perimortem_version_parse(zero_text);
  const perimortem_option_version release = perimortem_version_parse(release_text);
  const perimortem_option_version prerelease = perimortem_version_parse(suffix);
  const perimortem_option_version build = perimortem_version_parse(metadata);
  if (!zero.present || !release.present || prerelease.present || build.present ||
      release.value.major || release.value.minor != 10 || release.value.patch != 2) {
    return __LINE__;
  }

  const perimortem_version expected_zero = {0};

  const perimortem_version earlier_patch = {0, 10, 1};

  const U8 is_zero = perimortem_version_equal(zero.value, expected_zero);
  const U8 ordered = perimortem_version_less(earlier_patch, release.value);
  if (!is_zero || !ordered) {
    return __LINE__;
  }

  U8 output[7] = {[0] = 'x', [6] = 'y'};

  const perimortem_access_bytes too_short = {output, 5};

  const perimortem_option_view_bytes refused =
      perimortem_version_serialize(release.value, too_short);
  if (refused.data || output[0] != 'x') {
    return __LINE__;
  }

  const perimortem_access_bytes destination = {output, sizeof(output)};

  const perimortem_option_view_bytes serialized =
      perimortem_version_serialize(release.value, destination);
  const perimortem_view_bytes text = {serialized.data, serialized.size};

  const U8 matches = perimortem_view_bytes_equal(text, release_text);
  if (serialized.data != output || !matches || output[6] != 'y') {
    return __LINE__;
  }

  return 0;
}

typedef struct stream_buffer {
  U8 data[6];
  Count size;
  U32 requests;
} stream_buffer;

static void clear_stream(void* context) {
  stream_buffer* storage = context;
  storage->size = 0;
}

static Count stream_size(const void* context) {
  const stream_buffer* buffer = context;
  return buffer->size;
}

static perimortem_option_access_bytes resize_stream(void* context, Count size) {
  stream_buffer* buffer = context;
  buffer->requests++;
  if (size > sizeof(buffer->data)) {
    return (perimortem_option_access_bytes){0};
  }

  buffer->size = size;
  return (perimortem_option_access_bytes){buffer->data, size};
}

U32 perimortem_validation_streams(void) {
  stream_buffer buffer = {.data = {'a', 'b'}, .size = 2};

  const perimortem_resizable_bytes incomplete = {
    &buffer, resize_stream, 0, stream_size, clear_stream};

  const perimortem_binary_stream rejected_binary =
      perimortem_binary_stream_create(incomplete, PERIMORTEM_BYTE_ORDER_BIG);
  const perimortem_textual_stream rejected_textual = perimortem_textual_stream_create(incomplete);
  if (rejected_binary.valid || rejected_textual.valid) {
    return __LINE__;
  }

  const perimortem_resizable_bytes output = {
    &buffer, resize_stream, resize_stream, stream_size, clear_stream};

  perimortem_binary_stream binary =
      perimortem_binary_stream_create(output, PERIMORTEM_BYTE_ORDER_BIG);

  perimortem_textual_stream textual = perimortem_textual_stream_create(output);

  const U16 words[] = {0x1234};

  const perimortem_view_vector_u16 vector = {words, 1};

  const U8 written = perimortem_binary_stream_write_vector_u16(&binary, vector);
  const U8 number_written = perimortem_textual_stream_write_u8(&textual, 7);
  const U8 byte_written = perimortem_binary_stream_write_u8(&binary, '!');
  const U8 overflow = perimortem_binary_stream_write_u8(&binary, 1);
  const U8 invalid = perimortem_binary_stream_write_u8(&binary, 2);
  if (!written || !number_written || !byte_written || overflow || invalid || binary.valid ||
      buffer.size != 6 || buffer.requests != 4 || buffer.data[0] != 'a' || buffer.data[1] != 'b' ||
      buffer.data[2] != 0x12 || buffer.data[3] != 0x34 || buffer.data[4] != '7' ||
      buffer.data[5] != '!') {
    return __LINE__;
  }

  buffer.size = 2;
  buffer.requests = 0;

  const U8 flag_written = perimortem_textual_stream_write_flag(&textual, 1);
  const U8 invalid_real = perimortem_textual_stream_write_r64(&textual, __builtin_inf());
  if (!flag_written || invalid_real || textual.valid || buffer.size != 6 || buffer.requests != 1) {
    return __LINE__;
  }

  const U8 expected[] = "abtrue";
  const perimortem_view_bytes expected_text = {expected, sizeof(expected) - 1};

  const perimortem_view_bytes text = {buffer.data, buffer.size};

  if (!perimortem_view_bytes_equal(text, expected_text)) {
    return __LINE__;
  }

  return 0;
}

typedef struct codec_buffer {
  U8 bytes[256];
  Count size;
  U32 requests;
  U32 clears;
  U8 refuse;
} codec_buffer;

static void clear_codec(void* context) {
  codec_buffer* storage = context;
  storage->size = 0;
  storage->clears++;
}

static Count codec_size(const void* context) {
  const codec_buffer* buffer = context;
  return buffer->size;
}

static perimortem_option_access_bytes resize_codec(void* context, Count size) {
  codec_buffer* buffer = context;
  buffer->requests++;
  if (buffer->refuse || size > sizeof(buffer->bytes)) {
    return (perimortem_option_access_bytes){0};
  }

  buffer->size = size;
  return (perimortem_option_access_bytes){buffer->bytes, size};
}

U32 perimortem_validation_json(void) {
  const U8 input[] = "{\"a\":[null,true,-7,2.5,\"\"]}";
  const U8 key[] = "a";
  const perimortem_view_bytes source = {input, sizeof(input) - 1};

  const perimortem_view_bytes name = {key, 1};

  codec_buffer compiled = {0};

  const perimortem_resizable_bytes output = {
    &compiled, resize_codec, resize_codec, codec_size, clear_codec};

  const perimortem_resizable_bytes incomplete = {
    &compiled, resize_codec, resize_codec, codec_size, 0};

  const perimortem_option_view_bytes rejected = perimortem_json_compile(source, incomplete);
  if (rejected.data || compiled.requests != 0) {
    return __LINE__;
  }

  const perimortem_option_view_bytes result = perimortem_json_compile(source, output);
  if (result.data != compiled.bytes || compiled.requests != 1 || result.size != compiled.size) {
    return __LINE__;
  }

  const perimortem_view_bytes bytes = {result.data, result.size};

  const perimortem_json_value object = perimortem_json_open(bytes);
  const perimortem_json_value array = perimortem_json_get_member(object, name);
  const perimortem_json_value first_member = perimortem_json_get_member_at(object, 0);
  const perimortem_option_view_bytes first_name = perimortem_json_get_name(object, 0);
  const U8 object_kind = perimortem_json_get_kind(object);
  const U8 array_kind = perimortem_json_get_kind(array);
  const Count array_size = perimortem_json_get_size(array);
  if (object_kind != PERIMORTEM_JSON_OBJECT || array_kind != PERIMORTEM_JSON_ARRAY ||
      array_size != 5 || !array || array != first_member || !first_name.data ||
      first_name.size != 1 || first_name.data[0] != 'a') {
    return __LINE__;
  }

  const perimortem_json_value null_value = perimortem_json_get_element(array, 0);
  const perimortem_json_value flag = perimortem_json_get_element(array, 1);
  const perimortem_json_value integer = perimortem_json_get_element(array, 2);
  const perimortem_json_value real = perimortem_json_get_element(array, 3);
  const perimortem_json_value string = perimortem_json_get_element(array, 4);
  const perimortem_json_value missing = perimortem_json_get_element(array, 5);
  const perimortem_view_bytes text = perimortem_json_get_string(string);
  const U8 null_kind = perimortem_json_get_kind(null_value);
  const U8 missing_kind = perimortem_json_get_kind(missing);
  const U8 string_kind = perimortem_json_get_kind(string);
  const U8 flag_value = perimortem_json_get_boolean(flag);
  const S64 integer_value = perimortem_json_get_integer(integer);
  const R64 real_value = perimortem_json_get_real(real);
  if (null_kind != PERIMORTEM_JSON_NULL || missing_kind != PERIMORTEM_JSON_MISSING ||
      string_kind != PERIMORTEM_JSON_STRING || !text.data || text.size || !flag_value ||
      integer_value != -7 || real_value != 2.5) {
    return __LINE__;
  }

  codec_buffer formatted = {.bytes = {'x'}, .size = 1, .refuse = 1};

  const perimortem_resizable_bytes destination = {
    &formatted, resize_codec, resize_codec, codec_size, clear_codec};

  const perimortem_option_view_bytes refused = perimortem_json_format(object, destination);
  if (refused.data || formatted.size != 1 || formatted.bytes[0] != 'x' || formatted.requests != 1) {
    return __LINE__;
  }

  formatted.refuse = 0;

  const perimortem_option_view_bytes published = perimortem_json_format(object, destination);
  const perimortem_view_bytes rendered = {published.data, published.size};

  const U8 matches = perimortem_view_bytes_equal(rendered, source);
  if (!published.data || !matches || formatted.requests != 2) {
    return __LINE__;
  }

  compiled.bytes[0] = 0;

  const perimortem_json_value bad = perimortem_json_open(bytes);
  if (perimortem_json_get_kind(bad) != PERIMORTEM_JSON_MISSING) {
    return __LINE__;
  }

  return 0;
}

U32 perimortem_validation_png(void) {
  const U8 samples[] = {1, 2, 3, 4, 9, 10, 11, 12};

  const perimortem_view_bytes pixels = {samples, sizeof(samples)};

  const perimortem_matrix_size_2d dimensions = {{1, 2}};

  codec_buffer encoded = {.bytes = {'x'}, .size = 1};

  const perimortem_resizable_bytes output = {
    &encoded, resize_codec, resize_codec, codec_size, clear_codec};

  const perimortem_view_bytes short_pixels = {samples, sizeof(samples) - 1};

  const perimortem_option_view_bytes rejected =
      perimortem_png_encode(dimensions, short_pixels, output);
  if (rejected.data || encoded.requests || encoded.size != 1 || encoded.bytes[0] != 'x') {
    return __LINE__;
  }

  const perimortem_matrix_size_2d wrong_shape = {{1, 1}};

  const perimortem_option_view_bytes mismatched =
      perimortem_png_encode(wrong_shape, pixels, output);
  if (mismatched.data || encoded.requests || encoded.size != 1 || encoded.bytes[0] != 'x') {
    return __LINE__;
  }

  const perimortem_option_view_bytes png = perimortem_png_encode(dimensions, pixels, output);
  if (!png.data || png.data != encoded.bytes || png.size != encoded.size || encoded.requests != 1 ||
      encoded.clears) {
    return __LINE__;
  }

  codec_buffer decoded = {.bytes = {'y'}, .size = 1, .refuse = 1};

  const perimortem_resizable_bytes destination = {
    &decoded, resize_codec, resize_codec, codec_size, clear_codec};

  const perimortem_view_bytes source = {png.data, png.size};

  const perimortem_matrix_size_2d refused = perimortem_png_decode(source, destination);
  if (refused.axes[0] || refused.axes[1] || decoded.size != 1 || decoded.bytes[0] != 'y' ||
      decoded.requests != 1 || decoded.clears) {
    return __LINE__;
  }

  decoded.refuse = 0;

  const perimortem_matrix_size_2d shape = perimortem_png_decode(source, destination);
  const perimortem_view_bytes stored = {decoded.bytes, decoded.size};

  const U8 same_pixels = perimortem_view_bytes_equal(stored, pixels);
  if (shape.axes[0] != 1 || shape.axes[1] != 2 || !same_pixels || decoded.requests != 2) {
    return __LINE__;
  }

  // The second scanline uses filter 5. The CRC and zlib checksum cover the invalid scanline.
  const U8 bad_filter[] =
      "\x89PNG\r\n\x1a\n\0\0\0\x0dIHDR\0\0\0\x01\0\0\0\x02"
      "\x08\x06\0\0\0\x99\x81\xb6\x27"
      "\0\0\0\x15IDAT\x78\x01\x01\x0a\0\xf5\xff\0\x01\x02\x03\x04"
      "\x05\x09\x0a\x0b\x0c\0\xcd\0\x3a\xdd\xf7\xdd\x3c"
      "\0\0\0\0IEND\xae\x42\x60\x82";
  const perimortem_view_bytes malformed = {bad_filter, sizeof(bad_filter) - 1};

  const perimortem_matrix_size_2d failure = perimortem_png_decode(malformed, destination);
  if (failure.axes[0] || failure.axes[1] || decoded.size || decoded.clears != 1 ||
      decoded.requests != 3) {
    return __LINE__;
  }

  return 0;
}
