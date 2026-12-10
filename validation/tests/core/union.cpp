// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/core/storage/union.hpp"

#include "toolchain/validation/test.hpp"

#include "perimortem/core/view/null_terminated.hpp"
#include "validation/tests/move_only_value.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Validation;
using namespace Toolchain::Validation;

static Harness CoreUnion = {
  .name = "Core::Storage::Union",
};

VALIDATION_TEST(CoreUnion, null) {
  Storage::Union<U32, View::Bytes, Bool> value;

  EXPECT(value.is_null());
  EXPECT(!value.find<U32>());
  EXPECT(!value.find<View::Bytes>());
}

VALIDATION_TEST(CoreUnion, alternatives) {
  Storage::Union<U32, View::Bytes, Bool> bits(U32(42));
  Storage::Union<U32, View::Bytes, Bool> text("open"_view);
  Storage::Union<U32, View::Bytes, Bool> flag(True);

  auto check_bits = [&](U32 value) { EXPECT_EQ(value, U32(42)); };

  auto missing_bits = []() {};

  bits.find<U32>().visit(check_bits, missing_bits);

  auto check_text = [&](View::Bytes value) { EXPECT_TEXT(value, "open"_view); };

  auto missing_text = []() {};

  text.find<View::Bytes>().visit(check_text, missing_text);

  auto check_flag = [&](Bool value) { EXPECT(value); };

  auto missing_flag = []() {};

  flag.find<Bool>().visit(check_flag, missing_flag);
}

VALIDATION_TEST(CoreUnion, visit) {
  auto read = [](const auto& source) {
    auto count_empty = []() { return Count(1); };

    auto count_bits = [](U32 bits) { return Count(bits); };

    auto count_text = [](View::Bytes text) { return text.get_size(); };

    return source.visit(count_empty, count_bits, count_text);
  };

  Storage::Union<U32, View::Bytes> empty;
  Storage::Union<U32, View::Bytes> bits(U32(42));
  Storage::Union<U32, View::Bytes> text("visit"_view);
  EXPECT_EQ(read(empty), Count(1));
  EXPECT_EQ(read(bits), Count(42));
  EXPECT_EQ(read(text), Count(5));

  auto ignore_empty = []() {};

  auto increment_bits = [](U32& selected) -> void { selected++; };

  auto ignore_text = [](View::Bytes&) {};

  bits.visit(ignore_empty, increment_bits, ignore_text);

  auto reference_visitor = [&](U32 value) { EXPECT_EQ(value, U32(43)); };

  auto missing_reference_visitor = []() {};

  bits.find<U32>().visit(reference_visitor, missing_reference_visitor);
}

VALIDATION_TEST(CoreUnion, copy_move) {
  Storage::Union<U32, View::Bytes> first("copy"_view);
  Storage::Union<U32, View::Bytes> second(first);
  Storage::Union<U32, View::Bytes> third(Data::take(second));
  Storage::Union<U32, View::Bytes> copied;
  Storage::Union<U32, View::Bytes> moved;

  copied = first;
  moved = Data::take(copied);

  auto check_third = [&](View::Bytes value) { EXPECT_TEXT(value, "copy"_view); };

  auto missing_third = []() {};

  third.find<View::Bytes>().visit(check_third, missing_third);

  auto check_moved = [&](View::Bytes value) { EXPECT_TEXT(value, "copy"_view); };

  auto missing_moved = []() {};

  moved.find<View::Bytes>().visit(check_moved, missing_moved);

  moved = Storage::Union<U32, View::Bytes>();
  EXPECT(moved.is_null());
}

VALIDATION_TEST(CoreUnion, move_only_alternative) {
  MoveOnlyValue<U64> source(42);
  Storage::Union<MoveOnlyValue<U64>, U64> selected(Data::take(source));
  Storage::Union<MoveOnlyValue<U64>, U64> moved(Data::take(selected));
  auto found = moved.find<MoveOnlyValue<U64>>();

  ASSERT(found);

  auto reference_visitor = [&](const MoveOnlyValue<U64>& value) {
    EXPECT_EQ(value.get_value(), U64(42));
  };

  auto missing_reference_visitor = []() {};

  found.visit(reference_visitor, missing_reference_visitor);
  EXPECT_EQ(source.get_value(), U64(0));
}

static_assert(__is_constructible(Storage::Union<U64>, U64));
static_assert(!__is_convertible_to(U64, Storage::Union<U64>));
static_assert(!__is_constructible(Storage::Union<U64>, S32));
static_assert(!__is_constructible(Storage::Union<U64, S64>, S32));
static_assert(__is_constructible(Storage::Union<MoveOnlyValue<U64>, U64>, MoveOnlyValue<U64>&&));
static_assert(
    !__is_constructible(Storage::Union<MoveOnlyValue<U64>, U64>, const MoveOnlyValue<U64>&));
static_assert(!__is_constructible(
    Storage::Union<MoveOnlyValue<U64>, U64>,
    const Storage::Union<MoveOnlyValue<U64>, U64>&));
static_assert(__is_trivially_destructible(Storage::Union<View::Bytes, S64>));
