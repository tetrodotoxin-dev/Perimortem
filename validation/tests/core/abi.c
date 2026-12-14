// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "validation/tests/core/abi.h"

#include "perimortem/core/abi/access/matrix.h"
#include "perimortem/core/abi/access/vector.h"
#include "perimortem/core/abi/algorithm/hash.h"
#include "perimortem/core/abi/algorithm/search.h"
#include "perimortem/core/abi/algorithm/sort.h"
#include "perimortem/core/abi/data.h"
#include "perimortem/core/abi/diagnostics/log.h"
#include "perimortem/core/abi/diagnostics/time.h"
#include "perimortem/core/abi/math/range.h"
#include "perimortem/core/abi/math/scalar.h"
#include "perimortem/core/abi/reader/binary.h"
#include "perimortem/core/abi/reader/serial.h"
#include "perimortem/core/abi/reader/textual.h"
#include "perimortem/core/abi/synchronization/mutex.h"
#include "perimortem/core/abi/writer/binary.h"
#include "perimortem/core/abi/writer/serial.h"
#include "perimortem/core/abi/writer/textual.h"
#include "perimortem/system/abi/process/thread.h"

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

static U32 test_data(void) {
  U8 bytes[] = {1, 2, 3, 4};

  const U8 moved[] = {1, 1, 2, 3};

  void* destination = perimortem_data_move(bytes + 1, bytes, 3);
  const U8 matches = perimortem_data_compare(bytes, moved, 4);
  if (destination != bytes + 1 || !matches) {
    return __LINE__;
  }

  const U8 replacement[] = {5, 6};

  const U8 expected[] = {5, 6, 7, 7};

  perimortem_data_copy(bytes, replacement, 2);
  perimortem_data_set(bytes + 2, 7, 2);

  const U8 written = perimortem_data_compare(bytes, expected, 4);
  const U8 empty = perimortem_data_compare(0, 0, 0);
  if (!written || !empty) {
    return __LINE__;
  }

  return 0;
}

static U32 test_c_string(void) {
  const char buffer[] = {'a', 'b', 0, 'c'};

  const perimortem_view_bytes terminated = perimortem_view_bytes_from_c_string(buffer, 4);
  const perimortem_view_bytes bounded = perimortem_view_bytes_from_c_string(buffer, 1);
  const perimortem_view_bytes empty = perimortem_view_bytes_from_c_string(0, 4);
  if (terminated.size != 2 || terminated.data[1] != 'b' || bounded.size != 1 ||
      bounded.data[0] != 'a' || !empty.data || empty.size) {
    return __LINE__;
  }

  return 0;
}

static U32 test_range(void) {
  perimortem_range range = {2, 3};

  const perimortem_range next = {5, 2};

  const perimortem_range invalid = {0x7FFFFFFFFFFFFFFFULL, 1};

  const perimortem_option_count endpoint = perimortem_range_try_end(range);
  const perimortem_option_count absent = perimortem_range_try_end(invalid);
  const U8 adjacent = perimortem_range_has_overlap(range, next);
  const U8 included = perimortem_range_include(&range, 5);
  const U8 overlap = perimortem_range_has_overlap(range, next);
  const U8 rejected = perimortem_range_include(&range, 0x7FFFFFFFFFFFFFFFULL);
  const U8 valid = perimortem_range_is_valid(range);
  const U8 empty = perimortem_range_is_empty(range);
  if (endpoint != 5 || absent != PERIMORTEM_OPTION_COUNT_NONE || adjacent || !included ||
      !overlap || rejected || !valid || empty || range.start != 2 || range.size != 4) {
    return __LINE__;
  }

  return 0;
}

static U32 test_scalar(void) {
  const U64 empty = perimortem_scalar_bit_width(0);
  const U64 width = perimortem_scalar_bit_width(0x8000000000000000ULL);
  const R64 root = perimortem_scalar_sqrt(81.0);
  const R64 lower = perimortem_scalar_floor(-1.5);
  const R64 higher = perimortem_scalar_ceil(-1.5);
  if (empty || width != 64 || root != 9.0 || lower != -2.0 || higher != -1.0) {
    return __LINE__;
  }

  return 0;
}

static U32 test_matrix_2d(void) {
  U32 cells[] = {1, 2, 3, 4, 5, 6};

  const perimortem_access_vector_u32 values = {cells, 6};

  const perimortem_matrix_size_2d shape = {{3, 2}};

  const perimortem_matrix_point_2d middle = {{1, 1}};

  const perimortem_matrix_point_2d outside = {{-1, 1}};

  const perimortem_access_matrix_2d_u32 matrix =
      perimortem_access_matrix_2d_u32_create(shape, values);
  U32* cell = perimortem_access_matrix_2d_u32_get(matrix, middle);
  U32* missing = perimortem_access_matrix_2d_u32_get(matrix, outside);
  if (cell != cells + 4 || missing) {
    return __LINE__;
  }

  const perimortem_view_matrix_2d_u32 view = perimortem_access_matrix_2d_u32_get_view(matrix);
  *cell = 17;

  const U32 changed = perimortem_view_matrix_2d_u32_get(view, middle);
  const U32 zero = perimortem_view_matrix_2d_u32_get(view, outside);
  if (view.size.axes[0] != 3 || view.size.axes[1] != 2 || view.values.data != cells ||
      view.values.size != 6 || changed != 17 || zero) {
    return __LINE__;
  }

  return 0;
}

static U32 test_matrix_3d(void) {
  const R32 cells[] = {1, 2, 3, 4};

  const perimortem_view_vector_r32 values = {cells, 4};

  const perimortem_view_vector_r32 no_values = {0, 0};

  const perimortem_matrix_size_3d shape = {{2, 1, 2}};

  const perimortem_matrix_size_3d mismatch = {{2, 2, 2}};

  const perimortem_matrix_size_3d empty_axis = {{0xFFFFFFFFU, 0xFFFFFFFFU, 0}};

  const perimortem_matrix_size_3d overflow = {{0xFFFFFFFFU, 0xFFFFFFFFU, 2}};

  const perimortem_matrix_point_3d middle = {{0, 0, 1}};

  const perimortem_view_matrix_3d_r32 matrix = perimortem_view_matrix_3d_r32_create(shape, values);
  const perimortem_view_matrix_3d_r32 invalid =
      perimortem_view_matrix_3d_r32_create(mismatch, values);
  const perimortem_view_matrix_3d_r32 empty =
      perimortem_view_matrix_3d_r32_create(empty_axis, no_values);
  const perimortem_view_matrix_3d_r32 oversized =
      perimortem_view_matrix_3d_r32_create(overflow, no_values);
  const R32 selected = perimortem_view_matrix_3d_r32_get(matrix, middle);
  if (selected != 3 || invalid.size.axes[0] || invalid.values.size ||
      empty.size.axes[1] != 0xFFFFFFFFU || empty.values.size || oversized.size.axes[0] ||
      oversized.values.size) {
    return __LINE__;
  }

  return 0;
}

typedef struct mutex_test_context {
  perimortem_mutex mutex;
  Count count;
} mutex_test_context;

static void increment_shared_count(void* context) {
  mutex_test_context* state = context;
  for (Count i = 0; i < 1000; ++i) {
    perimortem_mutex_lock(&state->mutex);
    ++state->count;
    perimortem_mutex_unlock(&state->mutex);
  }
}

static U32 test_mutex(void) {
  const U8 name[] = "abi.mutex";
  const perimortem_view_bytes thread_name = {name, sizeof(name) - 1};

  mutex_test_context state;
  perimortem_process_thread thread;
  state.count = 0;
  perimortem_mutex_initialize(&state.mutex);

  const U8 started =
      perimortem_process_thread_start(thread_name, increment_shared_count, &state, &thread);
  if (started != PERIMORTEM_PROCESS_THREAD_STARTED) {
    perimortem_mutex_destroy(&state.mutex);
    return __LINE__;
  }

  increment_shared_count(&state);
  perimortem_process_thread_join(&thread);
  perimortem_mutex_destroy(&state.mutex);
  return state.count == 2000 ? 0 : __LINE__;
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

#define CHECK_ALGORITHM_VECTOR(type, suffix, low, high)                                  \
  do {                                                                                   \
    type elements[] = {high, low, high, low};                                            \
    const perimortem_view_vector_##suffix source = {elements, 4};                        \
    const perimortem_view_vector_##suffix empty = {0, 0};                                \
    const perimortem_access_vector_##suffix access = {elements, 4};                      \
    const perimortem_option_count match = perimortem_search_match_##suffix(source, low); \
    const perimortem_option_count min = perimortem_search_min_##suffix(source);          \
    const perimortem_option_count max = perimortem_search_max_##suffix(source);          \
    const perimortem_option_count absent = perimortem_search_max_##suffix(empty);        \
    if (match != 1 || min != 1 || max != 0 || absent != PERIMORTEM_OPTION_COUNT_NONE) {  \
      return __LINE__;                                                                   \
    }                                                                                    \
    const perimortem_access_vector_##suffix sorted = perimortem_sort_##suffix(access);   \
    if (sorted.data != elements || sorted.size != 4 || elements[0] != (low) ||           \
        elements[1] != (low) || elements[2] != (high) || elements[3] != (high)) {        \
      return __LINE__;                                                                   \
    }                                                                                    \
  } while (0)

static U32 test_algorithm_vectors(void) {
  CHECK_ALGORITHM_VECTOR(U8, u8, 7, 251);
  CHECK_ALGORITHM_VECTOR(U16, u16, 7, 60'000);
  CHECK_ALGORITHM_VECTOR(U32, u32, 7, 4'000'000'000U);
  CHECK_ALGORITHM_VECTOR(U64, u64, 7, 0xFEDCBA9876543210ULL);
  CHECK_ALGORITHM_VECTOR(S8, s8, -120, 5);
  CHECK_ALGORITHM_VECTOR(S16, s16, -30'000, 5);
  CHECK_ALGORITHM_VECTOR(S32, s32, -2'000'000'000, 5);
  CHECK_ALGORITHM_VECTOR(S64, s64, -8'000'000'000'000'000'000LL, 5);
  CHECK_ALGORITHM_VECTOR(R32, r32, -1.25f, 0.5f);
  CHECK_ALGORITHM_VECTOR(R64, r64, -2.125, 0.5);
  CHECK_ALGORITHM_VECTOR(Count, count, 7, 0x7FFFFFFFFFFFFFFFULL);
  return 0;
}

#undef CHECK_ALGORITHM_VECTOR

typedef struct candidate_context {
  U32 threshold;
  Count visited;
} candidate_context;

static U8 reaches_threshold(void* context, void* handle) {
  candidate_context* state = context;
  const U32* value = handle;
  ++state->visited;
  return value && *value >= state->threshold;
}

static U32 test_candidate(void) {
  U32 below = 2;
  U32 above = 9;
  void* handles[] = {0, &below, &below, &above};

  const perimortem_access_vector_handle access = perimortem_access_vector_handle_create(handles, 4);
  void** slot = perimortem_access_vector_handle_get(access, 2);
  if (slot != &handles[2]) {
    return __LINE__;
  }

  *slot = &above;

  const perimortem_view_vector_handle view = perimortem_access_vector_handle_get_view(access);
  const perimortem_view_vector_handle empty = perimortem_view_vector_handle_create(0, 0);
  const perimortem_view_vector_handle same = perimortem_view_vector_handle_create(handles, 4);
  const U8 equal = perimortem_view_vector_handle_equal(view, same);
  if (!equal) {
    return __LINE__;
  }

  candidate_context state = {8, 0};

  const perimortem_option_count found =
      perimortem_search_candidate(view, reaches_threshold, &state);
  if (found != 2 || state.visited != 3) {
    return __LINE__;
  }

  state.threshold = 10;
  state.visited = 0;

  const perimortem_option_count missing =
      perimortem_search_candidate(view, reaches_threshold, &state);
  const perimortem_option_count absent =
      perimortem_search_candidate(empty, reaches_threshold, &state);
  const perimortem_option_count no_callback = perimortem_search_candidate(view, 0, &state);
  if (missing != PERIMORTEM_OPTION_COUNT_NONE || absent != PERIMORTEM_OPTION_COUNT_NONE ||
      no_callback != PERIMORTEM_OPTION_COUNT_NONE || state.visited != 4) {
    return __LINE__;
  }

  return 0;
}

static U32 test_hash(void) {
  const U8 bytes[] = {8, 0, 4};

  const perimortem_view_bytes source = {bytes, sizeof(bytes)};

  const perimortem_view_bytes prefix = {bytes, 2};

  const U64 first = perimortem_hash_bytes(source);
  const U64 second = perimortem_hash_bytes(prefix);
  const U64 combined = perimortem_hash_rehash(first, second);
  const U64 reversed = perimortem_hash_rehash(second, first);
  const U64 expected = perimortem_hash_u64(19);
  const U64 count = perimortem_hash_count(19);
  const U64 negative = perimortem_hash_s32(-1);
  const U64 negative_bits = perimortem_hash_u64(0xFFFFFFFFFFFFFFFFULL);
  const U64 address = perimortem_hash_pointer(bytes);
  const U64 other_address = perimortem_hash_pointer(bytes + 1);
  if (first == second || combined == reversed || expected != count || negative != negative_bits ||
      address == other_address) {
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
  const perimortem_option_u8 byte = perimortem_textual_reader_read_byte(&reader);
  const perimortem_option_u64 zero = perimortem_textual_reader_read_unsigned(&reader, 10);
  const Count location = perimortem_textual_reader_get_location(&reader);
  const Count copy_location = perimortem_textual_reader_get_location(&copy);
  if (!byte.present || byte.value != '?' || !zero.present || zero.value != 0 || location != 3 ||
      copy_location != 0) {
    return __LINE__;
  }

  const perimortem_option_u8 flag = perimortem_textual_reader_read_flag(&reader);
  const perimortem_option_s64 signed_value = perimortem_textual_reader_read_signed(&reader);
  const perimortem_option_r32 real = perimortem_textual_reader_read_r32(&reader);
  const perimortem_option_r64 wide = perimortem_textual_reader_read_r64(&reader);
  const perimortem_option_u64 hexadecimal = perimortem_textual_reader_read_unsigned(&reader, 16);
  const Count size = perimortem_textual_reader_get_size(&reader);
  const Count end = perimortem_textual_reader_get_location(&reader);
  const U8 has_content = perimortem_textual_reader_has_content(&reader);
  if (!flag.present || flag.value || !signed_value.present || signed_value.value != -12 ||
      !real.present || real.value != 1.5F || !wide.present || wide.value != -2.25 ||
      !hexadecimal.present || hexadecimal.value != ~(U64)0 || size != source.size || end != size ||
      has_content) {
    return __LINE__;
  }

  const perimortem_option_u8 exhausted = perimortem_textual_reader_read_byte(&reader);
  const Count failure = perimortem_textual_reader_get_location(&reader);
  if (exhausted.present || failure != end) {
    return __LINE__;
  }

  perimortem_textual_reader_set_location(&reader, 2);

  const perimortem_option_u8 mismatch = perimortem_textual_reader_read_flag(&reader);
  const Count unchanged = perimortem_textual_reader_get_location(&reader);
  const perimortem_option_u64 recovered = perimortem_textual_reader_read_unsigned(&reader, 10);
  const Count recovered_location = perimortem_textual_reader_get_location(&reader);
  perimortem_textual_reader_reset(&reader);

  const Count reset = perimortem_textual_reader_get_location(&reader);
  if (mismatch.present || unchanged != 2 || !recovered.present || recovered.value != 0 ||
      recovered_location != 3 || reset != 0) {
    return __LINE__;
  }

  return 0;
}

static U32 test_binary_reader(void) {
  const U8 bytes[] = {0x12, 0x34, 0};

  const perimortem_view_bytes source = {bytes, sizeof(bytes)};

  perimortem_binary_reader reader =
      perimortem_binary_reader_create(source, PERIMORTEM_BYTE_ORDER_BIG);
  const perimortem_option_u32 short_read = perimortem_binary_reader_read_u32(&reader);
  const Count unchanged = perimortem_binary_reader_get_location(&reader);
  const perimortem_option_u16 big = perimortem_binary_reader_read_u16(&reader);
  const perimortem_option_u8 zero = perimortem_binary_reader_read_u8(&reader);
  const perimortem_option_view_bytes empty = perimortem_binary_reader_read_bytes(&reader, 0);
  const perimortem_option_view_bytes absent = perimortem_binary_reader_read_bytes(&reader, 1);
  if (short_read.present || unchanged != 0 || !big.present || big.value != 0x1234 ||
      !zero.present || zero.value != 0 || !empty.data || empty.size || absent.data) {
    return __LINE__;
  }

  reader = perimortem_binary_reader_create(source, PERIMORTEM_BYTE_ORDER_LITTLE);

  const perimortem_option_u16 little = perimortem_binary_reader_read_u16(&reader);
  return little.present && little.value == 0x3412 ? 0 : __LINE__;
}

static U32 test_serial_reader(void) {
  const U8 bytes[] = {0x21, 0, 0x11, 42, 0x21, 1, 0xA0};

  const perimortem_view_bytes source = {bytes, sizeof(bytes)};

  perimortem_serial_reader reader = perimortem_serial_reader_create(source);
  const perimortem_option_s64 mismatch = perimortem_serial_reader_read_value(&reader);
  const Count unchanged = perimortem_serial_reader_get_location(&reader);
  const perimortem_option_view_bytes empty = perimortem_serial_reader_read_blob(&reader);
  const perimortem_option_serial_value integer = perimortem_serial_reader_read(&reader);
  const perimortem_option_serial_value blob = perimortem_serial_reader_read(&reader);
  if (mismatch.present || unchanged != 0 || !empty.data || empty.size || !integer.present ||
      integer.value.blob_size != PERIMORTEM_OPTION_COUNT_NONE || integer.value.integer != -42 ||
      !blob.present || blob.value.blob_size != 1 || blob.value.blob != bytes + 6) {
    return __LINE__;
  }

  const perimortem_option_serial_value exhausted = perimortem_serial_reader_read(&reader);
  const Count end = perimortem_serial_reader_get_location(&reader);
  return !exhausted.present && end == source.size ? 0 : __LINE__;
}

static U32 test_binary_writer(void) {
  U8 bytes[7];
  const U16 values[] = {0x3456, 0x789A};

  const perimortem_access_bytes destination = {bytes, sizeof(bytes)};

  const perimortem_view_vector_u16 vector = {values, 2};

  perimortem_binary_writer writer =
      perimortem_binary_writer_create(destination, PERIMORTEM_BYTE_ORDER_BIG);
  const U8 scalar = perimortem_binary_writer_write_u16(&writer, 0x1234);
  const U8 array = perimortem_binary_writer_write_vector_u16(&writer, vector);
  const U8 full = perimortem_binary_writer_write_s16(&writer, -1);
  const perimortem_view_bytes view = perimortem_binary_writer_get_view(&writer);
  if (!scalar || !array || full || view.data != bytes || view.size != 6 || bytes[0] != 0x12 ||
      bytes[1] != 0x34 || bytes[2] != 0x34 || bytes[3] != 0x56 || bytes[4] != 0x78 ||
      bytes[5] != 0x9A) {
    return __LINE__;
  }

  perimortem_binary_writer_set_location(&writer, 1);

  const U8 invalid = perimortem_binary_writer_write_u8(&writer, 0);
  const Count location = perimortem_binary_writer_get_location(&writer);
  const Count size = perimortem_binary_writer_get_size(&writer);
  const U8 valid = perimortem_binary_writer_is_valid(&writer);
  if (invalid || valid || location != 1 || size != sizeof(bytes) || bytes[1] != 0x34) {
    return __LINE__;
  }

  writer = perimortem_binary_writer_create(destination, PERIMORTEM_BYTE_ORDER_LITTLE);

  const U8 little = perimortem_binary_writer_write_u16(&writer, 0x1234);
  if (!little || bytes[0] != 0x34 || bytes[1] != 0x12) {
    return __LINE__;
  }

  return 0;
}

static U32 test_serial_writer(void) {
  U8 bytes[6];
  const U8 data[] = {0xA0, 0};

  const perimortem_access_bytes destination = {bytes, sizeof(bytes)};

  const perimortem_view_bytes blob = {data, sizeof(data)};

  perimortem_serial_writer writer = perimortem_serial_writer_create(destination);
  const U8 value_written = perimortem_serial_writer_write_value(&writer, -42);
  const U8 blob_written = perimortem_serial_writer_write_blob(&writer, blob);
  const perimortem_view_bytes view = perimortem_serial_writer_get_view(&writer);
  const U8 full = perimortem_serial_writer_write_value(&writer, 0);
  const U8 valid = perimortem_serial_writer_is_valid(&writer);
  if (!value_written || !blob_written || full || valid || view.data != bytes || view.size != 6 ||
      bytes[0] != 0x11 || bytes[1] != 42 || bytes[2] != 0x21 || bytes[3] != 2 || bytes[4] != 0xA0 ||
      bytes[5] != 0) {
    return __LINE__;
  }

  return 0;
}

static U32 test_textual_writer(void) {
  U8 bytes[14];
  const U8 suffix[] = {0, '!'};

  const perimortem_access_bytes destination = {bytes, sizeof(bytes)};

  const perimortem_view_bytes raw = {suffix, sizeof(suffix)};

  perimortem_textual_writer writer = perimortem_textual_writer_create(destination);
  const U8 flag = perimortem_textual_writer_write_flag(&writer, 1);
  const U8 separator = perimortem_textual_writer_write_character(&writer, ' ');
  const U8 integer = perimortem_textual_writer_write_s64(&writer, -42);
  const U8 space = perimortem_textual_writer_write_character(&writer, ' ');
  const U8 real = perimortem_textual_writer_write_r64(&writer, 1.5);
  const U8 tail = perimortem_textual_writer_write_bytes(&writer, raw);
  const perimortem_view_bytes view = perimortem_textual_writer_get_view(&writer);
  const U8 expected[] = "true -42 1.5\0!";

  const perimortem_view_bytes text = {expected, sizeof(expected) - 1};

  const U8 equal = perimortem_view_bytes_equal(view, text);
  const U8 full = perimortem_textual_writer_write_u32(&writer, 1);
  const U8 valid = perimortem_textual_writer_is_valid(&writer);
  if (!flag || !separator || !integer || !space || !real || !tail || !equal || full || valid) {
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

  const R64 microseconds = perimortem_duration_convert_to_microseconds(1500);
  const R64 milliseconds = perimortem_duration_convert_to_milliseconds(1'500'000);
  const R64 seconds = perimortem_duration_convert_to_seconds(forward);
  if (microseconds != 1.5 || milliseconds != 1.5 || seconds != 2.5) {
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

  const U32 data_failure = test_data();
  if (data_failure) {
    return data_failure;
  }

  const U32 string_failure = test_c_string();
  if (string_failure) {
    return string_failure;
  }

  const U32 range_failure = test_range();
  if (range_failure) {
    return range_failure;
  }

  const U32 scalar_failure = test_scalar();
  if (scalar_failure) {
    return scalar_failure;
  }

  const U32 matrix_2d_failure = test_matrix_2d();
  if (matrix_2d_failure) {
    return matrix_2d_failure;
  }

  const U32 matrix_3d_failure = test_matrix_3d();
  if (matrix_3d_failure) {
    return matrix_3d_failure;
  }

  const U32 mutex_failure = test_mutex();
  if (mutex_failure) {
    return mutex_failure;
  }

  const U32 search_failure = test_search_exports();
  if (search_failure) {
    return search_failure;
  }

  const U32 algorithm_failure = test_algorithm_vectors();
  if (algorithm_failure) {
    return algorithm_failure;
  }

  const U32 candidate_failure = test_candidate();
  if (candidate_failure) {
    return candidate_failure;
  }

  const U32 hash_failure = test_hash();
  if (hash_failure) {
    return hash_failure;
  }

  const U32 reader_failure = test_textual_reader();
  if (reader_failure) {
    return reader_failure;
  }

  const U32 binary_reader_failure = test_binary_reader();
  if (binary_reader_failure) {
    return binary_reader_failure;
  }

  const U32 serial_reader_failure = test_serial_reader();
  if (serial_reader_failure) {
    return serial_reader_failure;
  }

  const U32 binary_failure = test_binary_writer();
  if (binary_failure) {
    return binary_failure;
  }

  const U32 serial_failure = test_serial_writer();
  if (serial_failure) {
    return serial_failure;
  }

  return test_textual_writer();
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

U32 perimortem_test_filter_log(void) {
  perimortem_log_set_level(PERIMORTEM_LOG_ERROR);
  perimortem_log_set_level(255);

  const U8 level = perimortem_log_get_level();
  if (level != PERIMORTEM_LOG_ERROR) {
    return __LINE__;
  }

  const perimortem_view_bytes message = {0, 0};

  const perimortem_log_source source = {0};

  perimortem_log_write(PERIMORTEM_LOG_WARNING, message, source);
  perimortem_log_write(255, message, source);
  return 0;
}

void perimortem_test_write_log(void) {
  const U8 message[] = "message";
  const U8 file[] = "file";
  const U8 function[] = "function";
  const perimortem_view_bytes text = {message, sizeof(message) - 1};

  const perimortem_log_source source = {
    .file = {file, sizeof(file) - 1},
    .function = {function, sizeof(function) - 1},
    .line = 42,
    .column = 7,
  };

  perimortem_log_write(PERIMORTEM_LOG_ERROR, text, source);
}
