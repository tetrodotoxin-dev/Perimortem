// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/core/storage/option.hpp"

#include "toolchain/validation/test.hpp"

#include "perimortem/core/access/bytes.hpp"
#include "perimortem/core/view/null_terminated.hpp"

using namespace Perimortem::Core;
using namespace Toolchain::Validation;

static Harness CoreOption = {
  .name = "Core::Storage::Option",
};

// Presence is useful in conditions, but it cannot stand in for the selected integer. Otherwise
// assigning an unread Option can quietly store one instead of the value its caller meant to
// extract.
static_assert(!__is_convertible_to(Storage::Option<U64>, U64));
static_assert(!__is_convertible_to(Storage::Option<U64&>, U64));
static_assert(requires(Storage::Option<U64> value) { value ? true : false; });
static_assert(requires(Storage::Option<U64&> value) { value ? true : false; });
static_assert(Bool(Storage::Option<U64>(U64(0))) == True);
static_assert(Bool(Storage::Option<U64>()) == False);
static_assert(Bool(Storage::Option<U64>(~U64(0))) == True);
constexpr auto callback = [] {
  U64 value = 0;
  return Bool(Storage::Option<U64&>(value)) == True && Bool(Storage::Option<U64&>()) == False;
};

static_assert(callback());

constexpr auto check_count() -> bool {
  static_assert(sizeof(Storage::Option<Count>) == sizeof(U64));
  static_assert(__is_trivially_copyable(Storage::Option<Count>));

  const Storage::Option<Count> zero(0);
  const Storage::Option<Count> largest(Count::max);
  const Storage::Option<Count> absent;
  const auto read = [](Count value) { return value; };

  const auto missing = [] { return Count(1); };

  const auto zero_value = zero.visit(read, missing);
  const auto largest_value = largest.visit(read, missing);
  const auto absent_value = absent.visit(read, missing);
  return zero && zero_value == 0 && largest && largest_value == Count::max && !absent &&
         absent_value == 1;
}

static_assert(check_count());

static_assert(sizeof(Storage::Option<View::Bytes>) == sizeof(View::Bytes));
static_assert(sizeof(Storage::Option<Access::Bytes>) == sizeof(Access::Bytes));

constexpr auto check_byte_ranges = [] {
  constexpr auto empty_view = ""_view;
  U8 byte = 7;
  const Storage::Option<View::Bytes> view(empty_view);
  const Storage::Option<Access::Bytes> access(Access::Bytes(byte, 0));
  const Storage::Option<View::Bytes> missing_view;
  const Storage::Option<Access::Bytes> missing_access;

  const auto check_view = [](View::Bytes value) { return value.get_data() && value.is_empty(); };

  const auto check_access = [&byte](Access::Bytes value) {
    return value.get_data() == &byte && value.is_empty();
  };

  const auto missing = [] { return false; };

  const bool observed_view = view.visit(check_view, missing);
  const bool observed_access = access.visit(check_access, missing);
  const bool absent_view = missing_view.visit(check_view, missing);
  const bool absent_access = missing_access.visit(check_access, missing);
  return observed_view && observed_access && !absent_view && !absent_access;
};

static_assert(check_byte_ranges());

class ReferenceBase {};

class ReferenceDerived final : public ReferenceBase {};

class MoveOnlyValue {
 public:
  MoveOnlyValue(S32 value) : value(value) {}

  MoveOnlyValue(const MoveOnlyValue&) = delete;
  MoveOnlyValue(MoveOnlyValue&& source) : value(source.value) { source.value = 0; }

  auto operator=(const MoveOnlyValue&) -> MoveOnlyValue& = delete;
  auto operator=(MoveOnlyValue&&) -> MoveOnlyValue& = delete;

  constexpr auto get() const -> S32 { return value; }

 private:
  S32 value;
};

class TrackedValue {
 public:
  struct Counts {
    Count constructions = 0;
    Count destructions = 0;
    Count copies = 0;
    Count moves = 0;
  };

  TrackedValue(S32 value, Counts& counts) : value(value), counts(counts) { counts.constructions++; }

  TrackedValue(const TrackedValue& source) : value(source.value), counts(source.counts) {
    counts.constructions++;
    counts.copies++;
  }

  TrackedValue(TrackedValue&& source) : value(source.value), counts(source.counts) {
    counts.constructions++;
    counts.moves++;
    source.value = 0;
  }

  ~TrackedValue() { counts.destructions++; }

  auto operator=(const TrackedValue&) -> TrackedValue& = delete;
  auto operator=(TrackedValue&&) -> TrackedValue& = delete;

  constexpr auto get() const -> S32 { return value; }

 private:
  S32 value;
  Counts& counts;
};

class StackValue {
 public:
  StackValue(S32 value, Count& destructions) : value(value), destructions(destructions) {}

  StackValue(const StackValue& source) : value(source.value), destructions(source.destructions) {}

  StackValue(StackValue&& source) : value(source.value), destructions(source.destructions) {
    source.moved = True;
  }

  ~StackValue() {
    if (!moved) {
      destructions++;
    }
  }

  auto increment() -> void { value++; }

  auto get() const -> S32 { return value; }

 private:
  S32 value;
  Bool moved = False;
  Count& destructions;
};

static auto create_stack_value(Count& destructions) -> Storage::Option<StackValue> {
  StackValue value(41, destructions);
  return Data::take(value);
}

VALIDATION_TEST(CoreOption, visits_none) {
  Storage::Option<const S32&> selected;

  auto reference_visitor = [](const S32&) { return Count(2); };

  auto missing_reference_visitor = []() { return Count(1); };

  Count branch = selected.visit(reference_visitor, missing_reference_visitor);

  EXPECT_EQ(branch, 1);
}

VALIDATION_TEST(CoreOption, visits_reference) {
  S32 value = 41;
  Storage::Option<S32&> selected(value);

  auto reference_visitor = [](S32& found) { found++; };

  auto missing_reference_visitor = []() {};

  selected.visit(reference_visitor, missing_reference_visitor);

  EXPECT_EQ(value, 42);
}

VALIDATION_TEST(CoreOption, copies_reference) {
  const S32 value = 42;
  Storage::Option<const S32&> first(value);
  Storage::Option<const S32&> second(first);

  auto reference_visitor = [](const S32& selected) { return selected; };

  auto missing_reference_visitor = []() { return S32(0); };

  S32 found = second.visit(reference_visitor, missing_reference_visitor);

  EXPECT_EQ(found, value);
}

VALIDATION_TEST(CoreOption, copies_value) {
  Storage::Option<S32> first(41);
  Storage::Option<S32> second(first);

  auto increment_second = [](S32& selected) { selected++; };

  auto missing_increment_second = []() {};

  second.visit(increment_second, missing_increment_second);

  auto read_first = [](S32 selected) { return selected; };

  auto missing_read_first = []() { return S32(0); };

  S32 first_value = first.visit(read_first, missing_read_first);
  auto read_second = [](S32 selected) { return selected; };

  auto missing_read_second = []() { return S32(0); };

  S32 second_value = second.visit(read_second, missing_read_second);

  EXPECT_EQ(first_value, 41);
  EXPECT_EQ(second_value, 42);
}

VALIDATION_TEST(CoreOption, owns_stack_value) {
  Count destructions = 0;

  {
    Storage::Option<StackValue> selected = create_stack_value(destructions);
    Storage::Option<StackValue> moved(Data::take(selected));

    auto increment_moved = [](StackValue& value) { value.increment(); };

    auto missing_increment_moved = []() {};

    moved.visit(increment_moved, missing_increment_moved);

    const Storage::Option<StackValue>& observed = moved;
    auto read_observed = [](const StackValue& value) { return value.get(); };

    auto missing_read_observed = []() { return S32(0); };

    S32 found = observed.visit(read_observed, missing_read_observed);

    EXPECT_EQ(found, 42);
  }

  EXPECT_EQ(destructions, Count(1));
}

VALIDATION_TEST(CoreOption, mutable_and_const_visitors) {
  Count owned_destructions = 0;
  Storage::Option<StackValue> owned = create_stack_value(owned_destructions);
  auto increment_owned = [](StackValue& value) { value.increment(); };

  auto missing_increment_owned = []() {};

  owned.visit(increment_owned, missing_increment_owned);

  const Storage::Option<StackValue>& const_owned = owned;
  auto read_owned = [](const StackValue& value) { return value.get(); };

  auto missing_read_owned = []() { return S32(0); };

  const S32 owned_value = const_owned.visit(read_owned, missing_read_owned);
  EXPECT_EQ(owned_value, 42);

  Count reference_destructions = 0;
  StackValue value(40, reference_destructions);
  Storage::Option<StackValue&> reference(value);
  auto increment_reference = [](StackValue& selected) { selected.increment(); };

  auto missing_increment_reference = []() {};

  reference.visit(increment_reference, missing_increment_reference);

  const Storage::Option<StackValue&>& const_reference = reference;
  auto increment_const_reference = [](StackValue& selected) { selected.increment(); };

  auto missing_increment_const_reference = []() {};

  const_reference.visit(increment_const_reference, missing_increment_const_reference);
  EXPECT_EQ(value.get(), 42);
}

VALIDATION_TEST(CoreOption, accepts_empty) {
  Count destructions = 0;
  Storage::Option<StackValue> selected = create_stack_value(destructions);
  selected = {};

  auto value_visitor = [](const StackValue&) { return Count(2); };

  auto missing_value_visitor = []() { return Count(1); };

  Count branch = selected.visit(value_visitor, missing_value_visitor);

  EXPECT_EQ(branch, Count(1));
  EXPECT_EQ(destructions, Count(1));
}

VALIDATION_TEST(CoreOption, empty_copy_and_move) {
  Storage::Option<S32> empty;
  Storage::Option<S32> copied(empty);
  Storage::Option<S32> moved(Data::take(empty));

  EXPECT_NOT(empty);
  EXPECT_NOT(copied);
  EXPECT_NOT(moved);
}

VALIDATION_TEST(CoreOption, assignment_transitions) {
  TrackedValue::Counts counts;
  {
    TrackedValue first(1, counts);
    TrackedValue second(2, counts);
    Storage::Option<TrackedValue> empty;
    Storage::Option<TrackedValue> selected(first);
    Storage::Option<TrackedValue> replacement(second);

    empty = selected;

    auto check_first = [&](const TrackedValue& value) { EXPECT_EQ(value.get(), 1); };

    auto missing_first = []() {};

    empty.visit(check_first, missing_first);

    selected = replacement;

    auto check_second = [&](const TrackedValue& value) { EXPECT_EQ(value.get(), 2); };

    auto missing_second = []() {};

    selected.visit(check_second, missing_second);

    replacement = Storage::Option<TrackedValue>();
    EXPECT_NOT(replacement);

    empty = Storage::Option<TrackedValue>();
    EXPECT_NOT(empty);

    auto* selected_address = &selected;
    selected = *selected_address;
    selected = Data::take(*selected_address);

    auto check_reassigned = [&](const TrackedValue& value) { EXPECT_EQ(value.get(), 2); };

    auto missing_reassigned = []() {};

    selected.visit(check_reassigned, missing_reassigned);

    Storage::Option<TrackedValue> move_source(first);
    empty = Data::take(move_source);
    EXPECT(move_source);

    auto check_copied = [&](const TrackedValue& value) { EXPECT_EQ(value.get(), 1); };

    auto missing_copied = []() {};

    empty.visit(check_copied, missing_copied);

    Storage::Option<TrackedValue> second_move_source(second);
    empty = Data::take(second_move_source);
    EXPECT(second_move_source);

    auto check_transferred = [&](const TrackedValue& value) { EXPECT_EQ(value.get(), 2); };

    auto missing_transferred = []() {};

    empty.visit(check_transferred, missing_transferred);
  }

  EXPECT_EQ(counts.constructions, counts.destructions);
}

VALIDATION_TEST(CoreOption, destroys_selected_values) {
  TrackedValue::Counts counts;
  {
    TrackedValue source(7, counts);
    {
      Storage::Option<TrackedValue> selected(source);
      EXPECT_EQ(counts.constructions, Count(2));
      EXPECT_EQ(counts.destructions, Count(0));

      selected = Storage::Option<TrackedValue>();
      EXPECT_EQ(counts.destructions, Count(1));
    }

    EXPECT_EQ(counts.destructions, Count(1));
  }

  EXPECT_EQ(counts.constructions, Count(2));
  EXPECT_EQ(counts.destructions, Count(2));
}

VALIDATION_TEST(CoreOption, owns_move_only_values) {
  Storage::Option<MoveOnlyValue> source(MoveOnlyValue(42));
  Storage::Option<MoveOnlyValue> moved(Data::take(source));

  EXPECT(source);

  auto check_source = [&](const MoveOnlyValue& value) { EXPECT_EQ(value.get(), 0); };

  auto missing_source = []() {};

  source.visit(check_source, missing_source);

  auto check_moved = [&](const MoveOnlyValue& value) { EXPECT_EQ(value.get(), 42); };

  auto missing_moved = []() {};

  moved.visit(check_moved, missing_moved);
}

VALIDATION_TEST(CoreOption, rebinds_references) {
  S32 first = 1;
  S32 second = 2;
  Storage::Option<S32&> selected(first);
  Storage::Option<S32&> replacement(second);

  selected = replacement;

  auto reference_visitor = [](S32& value) { value = 3; };

  auto missing_reference_visitor = []() {};

  selected.visit(reference_visitor, missing_reference_visitor);

  EXPECT_EQ(first, 1);
  EXPECT_EQ(second, 3);

  selected = {};

  EXPECT_NOT(selected);
}

template <typename type>
static constexpr Bool supports_indirection = requires(type value) { *value; };

template <typename type>
static constexpr Bool supports_arrow = requires(type value) { value.operator->(); };

static_assert(__is_trivially_copyable(Storage::Option<U64>));
static_assert(__is_trivially_destructible(Storage::Option<U64>));
static_assert(__is_trivially_copyable(Storage::Option<const S32&>));
static_assert(sizeof(Storage::Option<const S32&>) == sizeof(const S32*));
static_assert(!supports_indirection<Storage::Option<U64>>);
static_assert(!supports_indirection<Storage::Option<U64&>>);
static_assert(!supports_arrow<Storage::Option<U64>>);
static_assert(!supports_arrow<Storage::Option<U64&>>);
static_assert(__is_constructible(Storage::Option<const S32&>, const S32&));
static_assert(!__is_constructible(Storage::Option<const S32&>, S32&&));
static_assert(!__is_constructible(Storage::Option<const ReferenceBase&>, ReferenceDerived&&));
static_assert(__is_constructible(Storage::Option<StackValue>, StackValue&&));
static_assert(__is_constructible(Storage::Option<StackValue>, Storage::Option<StackValue>&&));
static_assert(!__is_constructible(Storage::Option<MoveOnlyValue>, const MoveOnlyValue&));
static_assert(__is_constructible(Storage::Option<MoveOnlyValue>, MoveOnlyValue&&));
