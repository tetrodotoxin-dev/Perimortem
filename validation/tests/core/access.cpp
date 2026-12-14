// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "toolchain/validation/test.hpp"

#include "perimortem/core/access/bytes.hpp"
#include "perimortem/core/access/vector.hpp"
#include "perimortem/core/storage/bytes.hpp"
#include "perimortem/core/storage/vector.hpp"

using namespace Perimortem::Core;
using namespace Toolchain::Validation;

static Harness CoreAccess = {.name = "Core::Access"};

static_assert(!__is_constructible(Access::Bytes));
static_assert(!__is_constructible(Access::Bytes, U8*, Count));
static_assert(Access::Vector<S32>(nullptr, Count::max).get_size() == 0);

template <typename bytes_type>
constexpr bool has_access = requires(bytes_type& bytes) { bytes.get_access(); };

static_assert(!has_access<Storage::Bytes<0>>);
static_assert(has_access<Storage::Bytes<1>>);
static_assert(!__is_convertible(Storage::Bytes<0>&, Access::Bytes));

VALIDATION_TEST(CoreAccess, empty_ranges) {
  U8 byte = 0;
  Access::Bytes bytes(byte, 0);
  EXPECT(bytes.is_empty());
  EXPECT_EQ(bytes.get_size(), Count(0));
  EXPECT_EQ(bytes.get_data(), &byte);
  EXPECT(bytes.get_view().is_empty());
  EXPECT(bytes.slice(0).is_empty());
  EXPECT_NOT(bytes[0]);

  Access::Vector<U32> values(nullptr, 8);
  EXPECT(values.is_empty());
  EXPECT_EQ(values.get_size(), Count(0));
  EXPECT(values.get_data() == nullptr);
  EXPECT(values.get_view().is_empty());
  EXPECT(values.slice(0).is_empty());
  EXPECT_NOT(values[0]);
}

VALIDATION_TEST(CoreAccess, bounds_vector) {
  S32 values[3] = {1, 2, 3};

  Access::Vector<S32> access(values);
  auto selected = access[2];
  ASSERT(selected);

  auto reference_visitor = [](S32& value) { value = 4; };

  auto none_visitor = []() {};

  selected.visit(reference_visitor, none_visitor);
  EXPECT_EQ(values[2], 4);

  EXPECT_NOT(access[3]);
  EXPECT_NOT(access[Count::max]);

  S32 empty_value = 0;
  Access::Vector<S32> empty(empty_value, 0);
  EXPECT(empty.get_data() == &empty_value);
  EXPECT_NOT(empty[0]);
  EXPECT(Access::Vector<S32>(nullptr, 0).is_empty());
  EXPECT(Access::Vector<S32>(nullptr, 3).is_empty());
}

VALIDATION_TEST(CoreAccess, bounds_bytes) {
  U8 values[3] = {1, 2, 3};

  Access::Bytes access(values);
  auto selected = access[2];
  ASSERT(selected);

  auto reference_visitor = [](U8& value) { value = 4; };

  auto none_visitor = []() {};

  selected.visit(reference_visitor, none_visitor);
  EXPECT_EQ(values[2], 4);

  EXPECT_NOT(access[3]);
  EXPECT_NOT(access[Count::max]);

  U8 empty_value = 0;
  Access::Bytes empty(empty_value, 0);
  EXPECT(empty.get_data() == &empty_value);
  EXPECT_NOT(empty[0]);
}

VALIDATION_TEST(CoreAccess, embedded_empty_storage) {
  Storage::Bytes<0> bytes;
  EXPECT(bytes.get_view().is_empty());

  Storage::Vector<U32, 0> values;
  auto value_access = values.get_access();
  EXPECT(value_access.is_empty());
  EXPECT(value_access.get_data() != nullptr);
}
