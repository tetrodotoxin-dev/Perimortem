// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/core/access/matrix.hpp"

#include "toolchain/validation/test.hpp"

#include "perimortem/core/math/point.hpp"
#include "perimortem/core/math/size.hpp"
#include "perimortem/core/storage/matrix.hpp"
#include "perimortem/core/view/matrix.hpp"

using namespace Perimortem::Core;
using namespace Toolchain::Validation;

static Harness CoreMatrix = {
  .name = "Core::Matrix",
};

VALIDATION_TEST(CoreMatrix, exact_shape) {
  const U32 values[] = {1, 2, 3, 4, 5, 6};

  View::Matrix<U32, 2> matrix(Math::Size<U32, 2>({{3, 2}}), View::Vector<U32>(values));

  EXPECT_EQ(matrix.get_extent(0), 3);
  EXPECT_EQ(matrix.get_extent(1), 2);
  EXPECT_EQ(matrix.get_value_count(), 6);

  EXPECT_EQ((matrix[Math::Point<S64, 2>({{1, 1}})]), U32(5));

  EXPECT_EQ((matrix[Math::Point<S64, 2>({{-1, 0}})]), U32(0));
  EXPECT_EQ((matrix[Math::Point<S64, 2>({{3, 0}})]), U32(0));
  EXPECT_EQ((matrix[Math::Point<S64, 2>({{0, 2}})]), U32(0));
}

VALIDATION_TEST(CoreMatrix, three_dimensions) {
  const U32 values[] = {0, 1, 2, 3, 4, 5, 6, 7};

  View::Matrix<U32, 3> matrix(Math::Size<U32, 3>({{2, 2, 2}}), View::Vector<U32>(values));

  EXPECT_EQ((matrix[Math::Point<S64, 3>({{1, 0, 1}})]), U32(5));
}

VALIDATION_TEST(CoreMatrix, invalid_shape) {
  const U32 values[] = {1, 2, 3};

  View::Matrix<U32, 2> mismatched(Math::Size<U32, 2>({{2, 2}}), View::Vector<U32>(values));
  EXPECT(mismatched.is_empty());
  EXPECT_EQ(mismatched.get_extent(0), 0);
  EXPECT_EQ(mismatched.get_value_count(), 0);

  View::Matrix<U32, 3> overflow(
      Math::Size<U32, 3>({{~U32{}, ~U32{}, ~U32{}}}), View::Vector<U32>());
  EXPECT(overflow.is_empty());
  EXPECT_EQ(overflow.get_extent(0), 0);

  U32 writable_values[] = {1, 2, 3};

  auto writable_mismatch =
      Access::Matrix<U32, 2>(Math::Size<U32, 2>({{2, 2}}), Access::Vector<U32>(writable_values));
  EXPECT(writable_mismatch.is_empty());
  EXPECT_EQ(writable_mismatch.get_extent(0), 0);
  EXPECT_EQ(writable_mismatch.get_value_count(), 0);

  Access::Matrix<U32, 3> writable_overflow(
      Math::Size<U32, 3>({{~U32{}, ~U32{}, ~U32{}}}), Access::Vector<U32>());
  EXPECT(writable_overflow.is_empty());
  EXPECT_EQ(writable_overflow.get_extent(0), 0);
  EXPECT_EQ(writable_overflow.get_value_count(), 0);
}

VALIDATION_TEST(CoreMatrix, empty_axis) {
  View::Matrix<U32, 2> matrix(Math::Size<U32, 2>({{0, 4}}), View::Vector<U32>());
  EXPECT(matrix.is_empty());
  EXPECT_EQ(matrix.get_extent(0), 0);
  EXPECT_EQ(matrix.get_extent(1), 4);
  EXPECT_EQ(matrix.get_value_count(), 0);

  U32 writable_anchor = 0;
  auto writable =
      Access::Matrix<U32, 2>(Math::Size<U32, 2>({{0, 4}}), Access::Vector<U32>(writable_anchor, 0));
  EXPECT(writable.is_empty());
  EXPECT_EQ(writable.get_extent(0), 0);
  EXPECT_EQ(writable.get_extent(1), 4);
  EXPECT_EQ(writable.get_value_count(), 0);
}

VALIDATION_TEST(CoreMatrix, late_empty_axis) {
  constexpr U32 extent = U32(-1);
  const Math::Size<U32, 4> shape({{extent, extent, extent, 0}});
  View::Matrix<U32, 4> view(shape, View::Vector<U32>());
  U32 anchor = 0;
  Access::Matrix<U32, 4> access(shape, Access::Vector<U32>(anchor, 0));

  EXPECT(view.is_empty());
  EXPECT_EQ(view.get_extent(2), extent);
  EXPECT_EQ(view.get_extent(3), 0);
  EXPECT_EQ(view.get_value_count(), 0);
  EXPECT(access.is_empty());
  EXPECT_EQ(access.get_extent(2), extent);
  EXPECT_EQ(access.get_extent(3), 0);
  EXPECT_EQ(access.get_value_count(), 0);
}

VALIDATION_TEST(CoreMatrix, writable_access) {
  U32 values[] = {1, 2, 3, 4};

  auto matrix = Access::Matrix<U32, 2>(Math::Size<U32, 2>({{2, 2}}), Access::Vector<U32>(values));
  auto selected = matrix[Math::Point<S64, 2>({{0, 1}})];
  ASSERT(selected);

  const auto write = [](U32& value) { value = 9; };

  const auto unavailable = []() {};

  selected.visit(write, unavailable);
  EXPECT_NOT((matrix[Math::Point<S64, 2>({{-1, 0}})]));
  EXPECT_NOT((matrix[Math::Point<S64, 2>({{2, 0}})]));
  EXPECT_NOT((matrix[Math::Point<S64, 2>({{0, 2}})]));
  EXPECT_EQ(values[2], 9);

  View::Matrix<U32, 2> view = matrix;
  EXPECT_EQ((view[Math::Point<S64, 2>({{0, 1}})]), U32(9));
}

VALIDATION_TEST(CoreMatrix, embedded_storage) {
  Storage::Matrix<U32, 3, 2> matrix = {{1, 2, 3, 4, 5, 6}};

  EXPECT_EQ(matrix.get_extent(0), 3);
  EXPECT_EQ(matrix.get_extent(1), 2);
  EXPECT_EQ(matrix.get_value_count(), 6);

  Access::Matrix<U32, 2> access = matrix;
  auto selected = access[Math::Point<S64, 2>({{1, 1}})];
  ASSERT(selected);

  auto reference_visitor = [](U32& value) { value = 9; };

  auto none_visitor = []() {};

  selected.visit(reference_visitor, none_visitor);

  View::Matrix<U32, 2> view = matrix;
  EXPECT_EQ((view[Math::Point<S64, 2>({{1, 1}})]), U32(9));
}

VALIDATION_TEST(CoreMatrix, embedded_default_values) {
  constexpr Storage::Matrix<U32, 2, 2> matrix;
  static_assert(matrix.get_value_count() == 4);

  auto selected = matrix[Math::Point<S64, 2>({{1, 1}})];
  ASSERT(selected);

  auto reference_visitor = [&](const U32& value) { EXPECT_EQ(value, 0); };

  auto none_visitor = []() {};

  selected.visit(reference_visitor, none_visitor);
}
