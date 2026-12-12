// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "validation/tests/core/abi.h"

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

  const perimortem_view_bytes view = perimortem_view_bytes_create(bytes, sizeof(bytes));
  const perimortem_view_bytes empty_view = perimortem_view_bytes_create(0, 0);
  const perimortem_view_bytes absent_view = perimortem_view_bytes_create(0, sizeof(bytes));
  if (empty_view.data || empty_view.size || absent_view.data || !absent_view.size) {
    return __LINE__;
  }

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
  if (!equal || !different || empty_slice.data || empty_slice.size) {
    return __LINE__;
  }

  const perimortem_access_bytes access = perimortem_access_bytes_create(bytes, sizeof(bytes));
  const perimortem_access_bytes empty_access = perimortem_access_bytes_create(bytes, 0);
  const perimortem_access_bytes absent_access = perimortem_access_bytes_create(0, sizeof(bytes));
  const U8 access_is_empty = perimortem_access_bytes_is_empty(empty_access);
  if (!access_is_empty || empty_access.data != bytes || empty_access.size || absent_access.data) {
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

U32 perimortem_test_core_exports(void) {
  const U32 failure = test_byte_exports();
  if (failure) {
    return failure;
  }

  return test_uuid_exports();
}
