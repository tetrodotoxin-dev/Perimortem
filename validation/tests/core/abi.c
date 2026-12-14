// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "validation/tests/core/abi.h"

#include "perimortem/core/abi/access/vector.h"
#include "perimortem/core/abi/algorithm/search.h"
#include "perimortem/core/abi/diagnostics/log.h"
#include "perimortem/core/abi/diagnostics/time.h"
#include "perimortem/core/abi/reader/textual.h"

C_LINKAGE perimortem_view_bytes perimortem_test_view(const U8* data, Count size) {
  return (perimortem_view_bytes){data, size};
}

C_LINKAGE perimortem_access_bytes perimortem_test_access(U8* data, Count size) {
  return (perimortem_access_bytes){data, size};
}

C_LINKAGE perimortem_uuid perimortem_test_uuid(U64 high, U64 low) {
  return (perimortem_uuid){high, low};
}

static U32 test_byte_exports(void) {
  U8 bytes[] = {4, 0, 7};

  const perimortem_view_bytes view = {bytes, sizeof(bytes)};

  const perimortem_option_view_bytes created = perimortem_view_bytes_create(bytes, sizeof(bytes));
  const perimortem_option_view_bytes empty = perimortem_view_bytes_create(0, 0);
  const perimortem_option_view_bytes absent = perimortem_view_bytes_create(0, sizeof(bytes));
  if (created.data != bytes || created.size != sizeof(bytes) || !empty.data || empty.size ||
      absent.data || absent.size) {
    return __LINE__;
  }

  const perimortem_view_bytes empty_view = {empty.data, empty.size};

  const U8 view_is_empty = perimortem_view_bytes_is_empty(empty_view);
  const U8 outside = perimortem_view_bytes_get(view, sizeof(bytes));
  const U8 last = perimortem_view_bytes_get(view, 2);
  const U8* read = perimortem_view_bytes_get_data(view);
  const Count read_size = perimortem_view_bytes_get_size(view);
  if (!view_is_empty || outside || last != 7 || read != bytes || read_size != sizeof(bytes)) {
    return __LINE__;
  }

  const perimortem_view_bytes suffix = perimortem_view_bytes_slice(view, 2, sizeof(bytes));
  const perimortem_view_bytes expected = {bytes + 2, 1};

  const perimortem_view_bytes empty_slice = perimortem_view_bytes_slice(view, sizeof(bytes), 1);
  const U8 equal = perimortem_view_bytes_equal(suffix, expected);
  const U8 different = perimortem_view_bytes_not_equal(view, suffix);
  if (!equal || !different || !empty_slice.data || empty_slice.size) {
    return __LINE__;
  }

  const perimortem_option_access_bytes created_access =
      perimortem_access_bytes_create(bytes, sizeof(bytes));
  const perimortem_option_access_bytes created_empty = perimortem_access_bytes_create(bytes, 0);
  const perimortem_option_access_bytes absent_access = perimortem_access_bytes_create(0, 0);
  if (created_access.data != bytes || created_access.size != sizeof(bytes) ||
      created_empty.data != bytes || created_empty.size || absent_access.data ||
      absent_access.size) {
    return __LINE__;
  }

  const perimortem_access_bytes access = {created_access.data, created_access.size};

  const perimortem_access_bytes empty_access = {created_empty.data, created_empty.size};

  const U8 access_is_empty = perimortem_access_bytes_is_empty(empty_access);
  if (!access_is_empty) {
    return __LINE__;
  }

  U8* address = perimortem_access_bytes_get_data(access);
  const Count write_size = perimortem_access_bytes_get_size(access);
  U8* selected = perimortem_access_bytes_get(access, 1);
  const U8* missing = perimortem_access_bytes_get(access, sizeof(bytes));
  const U8* empty_missing = perimortem_access_bytes_get(empty_access, 0);
  if (address != bytes || write_size != sizeof(bytes) || selected != bytes + 1 || missing ||
      empty_missing) {
    return __LINE__;
  }

  *selected = 8;

  const perimortem_access_bytes writable_suffix =
      perimortem_access_bytes_slice(access, 1, sizeof(bytes));
  const perimortem_access_bytes empty_writable_slice =
      perimortem_access_bytes_slice(access, sizeof(bytes), 1);
  const perimortem_view_bytes observed = perimortem_access_bytes_get_view(writable_suffix);
  const U8 changed = perimortem_view_bytes_get(observed, 0);
  if (changed != 8 || observed.data != selected || observed.size != 2 ||
      empty_writable_slice.data != bytes || empty_writable_slice.size) {
    return __LINE__;
  }

  return 0;
}

static U32 test_uuid_exports(void) {
  const perimortem_uuid zero = perimortem_uuid_create(0, 0);
  const perimortem_uuid first = perimortem_uuid_create(5, 9);
  const perimortem_uuid second = perimortem_uuid_create(6, 1);
  const perimortem_uuid words = perimortem_uuid_get_value(first);
  const U8 zero_is_set = perimortem_uuid_is_set(zero);
  const U8 first_is_set = perimortem_uuid_is_set(first);
  const U8 equal = perimortem_uuid_equal(first, words);
  const U8 different = perimortem_uuid_not_equal(first, second);
  const U8 less = perimortem_uuid_less(first, second);
  if (words.high != 5 || words.low != 9 || zero_is_set || !first_is_set || !equal || !different ||
      !less) {
    return __LINE__;
  }

  return 0;
}

static U32 test_search_exports(void) {
  const U8 bytes[] = {4, 0, 7, 0, 7};

  const U8 missing_bytes[] = {7, 7};

  const perimortem_view_bytes source = {bytes, sizeof(bytes)};

  const perimortem_view_bytes query = {bytes + 1, 2};

  const perimortem_view_bytes missing = {missing_bytes, sizeof(missing_bytes)};

  const perimortem_view_bytes empty = {0, 0};

  const perimortem_option_count match = perimortem_search_match_bytes(source, query);
  const perimortem_option_count empty_match = perimortem_search_match_bytes(source, empty);
  const perimortem_option_count absent = perimortem_search_match_bytes(source, missing);
  if (match != 1 || empty_match != 0 || absent != PERIMORTEM_OPTION_COUNT_NONE) {
    return __LINE__;
  }

  const perimortem_option_count first = perimortem_search_match_byte(source, 4);
  const perimortem_option_count later = perimortem_search_match_byte(source, 7);
  const perimortem_option_count absent_byte = perimortem_search_match_byte(source, 9);
  const perimortem_option_count empty_byte = perimortem_search_match_byte(empty, 0);
  if (first != 0 || later != 2 || absent_byte != PERIMORTEM_OPTION_COUNT_NONE ||
      empty_byte != PERIMORTEM_OPTION_COUNT_NONE) {
    return __LINE__;
  }

  return 0;
}

static_assert(sizeof(perimortem_textual_reader) == 24);
static_assert(alignof(perimortem_textual_reader) == 8);

static U32 test_textual_reader(void) {
  const U8 text[] = "? 0 False -12 1.5 -2.25 ffffffffffffffff";

  const perimortem_view_bytes source = {text, sizeof(text) - 1};

  perimortem_textual_reader reader = perimortem_textual_reader_create(source);
  const perimortem_textual_reader copy = reader;
  const U8 byte = perimortem_textual_reader_read_byte(&reader);
  const U64 zero = perimortem_textual_reader_read_unsigned(&reader, 10);
  const perimortem_option_count location = perimortem_textual_reader_get_location(&reader);
  const perimortem_option_count copy_location = perimortem_textual_reader_get_location(&copy);
  if (byte != '?' || zero != 0 || location != 3 || copy_location != 0) {
    return __LINE__;
  }

  const U8 flag = perimortem_textual_reader_read_flag(&reader);
  const S64 signed_value = perimortem_textual_reader_read_signed(&reader);
  const R32 real = perimortem_textual_reader_read_r32(&reader);
  const R64 wide = perimortem_textual_reader_read_r64(&reader);
  const U64 hexadecimal = perimortem_textual_reader_read_unsigned(&reader, 16);
  const Count size = perimortem_textual_reader_get_size(&reader);
  const perimortem_option_count end = perimortem_textual_reader_get_location(&reader);
  const U8 has_content = perimortem_textual_reader_has_content(&reader);
  const U8 is_valid = perimortem_textual_reader_is_valid(&reader);
  if (flag || signed_value != -12 || real != 1.5F || wide != -2.25 || hexadecimal != ~(U64)0 ||
      size != source.size || end != size || has_content || !is_valid) {
    return __LINE__;
  }

  const U8 exhausted = perimortem_textual_reader_read_byte(&reader);
  const perimortem_option_count failure = perimortem_textual_reader_get_location(&reader);
  const U8 skipped = perimortem_textual_reader_read_flag(&reader);
  if (exhausted || failure != PERIMORTEM_OPTION_COUNT_NONE || skipped) {
    return __LINE__;
  }

  perimortem_textual_reader_set_location(&reader, size + 1);

  const U8 invalid = perimortem_textual_reader_is_valid(&reader);
  perimortem_textual_reader_set_location(&reader, 2);

  const U64 recovered = perimortem_textual_reader_read_unsigned(&reader, 10);
  const perimortem_option_count recovered_location =
      perimortem_textual_reader_get_location(&reader);
  perimortem_textual_reader_reset(&reader);

  const perimortem_option_count reset = perimortem_textual_reader_get_location(&reader);
  if (invalid || recovered != 0 || recovered_location != 3 || reset != 0) {
    return __LINE__;
  }

  return 0;
}

U32 perimortem_test_time(U64 expected_boot) {
  const U64 boot = perimortem_time_boot();
  const U64 first = perimortem_time_now();
  const U64 second = perimortem_time_now();
  if (boot != expected_boot || first < boot || second < first) {
    return __LINE__;
  }

  const U64 earlier = 10'250'000'000;
  const U64 later = 12'750'000'000;
  const U64 forward = perimortem_time_measure(earlier, later);
  const U64 reverse = perimortem_time_measure(later, earlier);
  const U64 same = perimortem_time_measure(first, first);
  if (forward != 2'500'000'000 || forward != reverse || same != 0) {
    return __LINE__;
  }

  return 0;
}

U32 perimortem_test_core_exports(void) {
  const U32 byte_failure = test_byte_exports();
  if (byte_failure) {
    return byte_failure;
  }

  const U32 uuid_failure = test_uuid_exports();
  if (uuid_failure) {
    return uuid_failure;
  }

  const U32 search_failure = test_search_exports();
  if (search_failure) {
    return search_failure;
  }

  return test_textual_reader();
}

#define CHECK_VECTOR(type, suffix, value)                                                         \
  do {                                                                                            \
    type elements[] = {0, 1, 2};                                                                  \
    const perimortem_access_vector_##suffix access =                                              \
        perimortem_access_vector_##suffix##_create(elements, 3);                                  \
    const perimortem_access_vector_##suffix tail =                                                \
        perimortem_access_vector_##suffix##_slice(access, 1, 3);                                  \
    type* selected = perimortem_access_vector_##suffix##_get(tail, 1);                            \
    if (tail.data != elements + 1 || tail.size != 2 || selected != elements + 2) {                \
      return __LINE__;                                                                            \
    }                                                                                             \
    const perimortem_view_vector_##suffix view =                                                  \
        perimortem_access_vector_##suffix##_get_view(tail);                                       \
    const perimortem_view_vector_##suffix expected =                                              \
        perimortem_view_vector_##suffix##_create(elements + 1, 2);                                \
    *selected = value;                                                                            \
    const type last = perimortem_view_vector_##suffix##_get(view, 1);                             \
    const type outside = perimortem_view_vector_##suffix##_get(view, 2);                          \
    const U8 equal = perimortem_view_vector_##suffix##_equal(view, expected);                     \
    if (view.data != elements + 1 || view.size != 2 || last != value || outside != 0 || !equal) { \
      return __LINE__;                                                                            \
    }                                                                                             \
  } while (0)

U32 perimortem_test_vector_exports(void) {
  CHECK_VECTOR(U8, u8, 250);
  CHECK_VECTOR(U16, u16, 60'000);
  CHECK_VECTOR(U32, u32, 4'000'000'000);
  CHECK_VECTOR(U64, u64, 0xFEDCBA9876543210ULL);
  CHECK_VECTOR(S8, s8, -120);
  CHECK_VECTOR(S16, s16, -30'000);
  CHECK_VECTOR(S32, s32, -2'000'000'000);
  CHECK_VECTOR(S64, s64, -8'000'000'000'000'000'000LL);
  CHECK_VECTOR(R32, r32, -1.25f);
  CHECK_VECTOR(R64, r64, -2.125);

  U32 storage = 0;
  const perimortem_access_vector_u32 empty_access =
      perimortem_access_vector_u32_create(&storage, 0);
  const perimortem_access_vector_u32 absent_access = perimortem_access_vector_u32_create(0, 1);
  const perimortem_view_vector_u32 empty_view = perimortem_access_vector_u32_get_view(empty_access);
  const perimortem_view_vector_u32 absent_view = perimortem_view_vector_u32_create(0, 1);
  const U8 access_is_empty = perimortem_access_vector_u32_is_empty(empty_access);
  const U32* missing = perimortem_access_vector_u32_get(empty_access, 0);
  if (!access_is_empty || empty_access.data != &storage || missing || absent_access.data ||
      empty_view.data || empty_view.size || absent_view.data || !absent_view.size) {
    return __LINE__;
  }

  return 0;
}

#undef CHECK_VECTOR

static void capture_log(
    void* context,
    U8 level,
    perimortem_view_bytes message,
    perimortem_log_source location) {
  U32* matches = context;
  const U8 expected_message[] = "message";
  const U8 expected_file[] = "file";
  const U8 expected_function[] = "function";
  const perimortem_view_bytes text = {expected_message, sizeof(expected_message) - 1};

  const perimortem_view_bytes file = {expected_file, sizeof(expected_file) - 1};

  const perimortem_view_bytes function = {expected_function, sizeof(expected_function) - 1};

  const U8 message_matches = perimortem_view_bytes_equal(message, text);
  const U8 file_matches = perimortem_view_bytes_equal(location.file, file);
  const U8 function_matches = perimortem_view_bytes_equal(location.function, function);
  if (level == PERIMORTEM_LOG_ERROR && message_matches && file_matches && function_matches &&
      location.line == 42 && location.column == 7) {
    ++*matches;
  } else {
    *matches |= 0x80000000U;
  }
}

void perimortem_test_capture_log(U32* matches) {
  perimortem_log_set_sink(capture_log, matches);
}

void perimortem_test_clear_log(void) {
  perimortem_log_set_sink(0, 0);
}
