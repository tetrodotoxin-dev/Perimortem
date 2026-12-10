// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/core/storage/result.hpp"

#include "toolchain/validation/test.hpp"

#include "perimortem/core/view/null_terminated.hpp"
#include "perimortem/memory/thread/bytes.hpp"
#include "validation/tests/move_only_value.hpp"
#include "validation/tests/tracked_value.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Memory;
using namespace Perimortem::Validation;
using namespace Toolchain::Validation;

static Harness CoreStorageResult = {
  .name = "Core::Storage::Result",
};

enum class ResultError : U8 {
  Unknown = U8(-1),
  Rejected = 0,
};

class ResultValue {
 public:
  ResultValue(S32 value, Count& live_values) : value(value), live_values(live_values) {
    live_values++;
  }

  ResultValue(const ResultValue& source) : value(source.value), live_values(source.live_values) {
    live_values++;
  }

  ResultValue(ResultValue&& source) : value(source.value), live_values(source.live_values) {
    live_values++;
    source.value = 0;
  }

  ~ResultValue() { live_values--; }

  auto increment() -> void { value++; }

  auto get() const -> S32 { return value; }

 private:
  S32 value;
  Count& live_values;
};

class OwnedResultError {
 public:
  ~OwnedResultError() {}
};

template <typename error_type>
concept SupportedResultError = requires { typename Storage::Result<S32, error_type>; };

static auto create_value(Count& live_values) -> Storage::Result<ResultValue, ResultError> {
  ResultValue value(41, live_values);
  return Data::take(value);
}

VALIDATION_TEST(CoreStorageResult, visits_value) {
  Storage::Result<S32, ResultError> selected(S32(41));
  const auto increment = [](S32& value) { value++; };

  const auto ignore = [](ResultError) {};

  selected.visit(increment, ignore);

  const auto read = [](S32 value) { return value; };

  const auto rejected = [](ResultError) { return S32(0); };

  const auto& observed = selected;
  EXPECT_EQ(observed.visit(read, rejected), S32(42));
}

VALIDATION_TEST(CoreStorageResult, visits_error) {
  Storage::Result<S32, ResultError> selected(ResultError::Rejected);
  Storage::Result<S32, ResultError> copied(selected);
  Storage::Result<S32, ResultError> moved(Data::take(copied));
  const auto unexpected = [](S32) { return ResultError::Unknown; };

  const auto read = [](ResultError error) { return error; };

  EXPECT(moved.visit(unexpected, read) == ResultError::Rejected);
}

VALIDATION_TEST(CoreStorageResult, reference) {
  S32 value = 41;
  Storage::Result<S32&, ResultError> selected(value);
  const auto increment = [](S32& value) { value++; };

  const auto ignore = [](ResultError) {};

  selected.visit(increment, ignore);
  EXPECT_EQ(value, S32(42));
}

VALIDATION_TEST(CoreStorageResult, dynamic_value) {
  Storage::Result<Thread::Bytes, ResultError> selected(Thread::Bytes("owned"_view));
  const auto extend = [](Thread::Bytes& value) { value.concat(" value"_view); };

  const auto ignore = [](ResultError) {};

  selected.visit(extend, ignore);

  const auto read = [](const Thread::Bytes& value) { return value.get_view(); };

  const auto rejected = [](ResultError) { return View::Bytes(); };

  const auto& observed = selected;
  EXPECT_TEXT(observed.visit(read, rejected), "owned value"_view);
}

VALIDATION_TEST(CoreStorageResult, lifetime) {
  Count live_values = 0;
  {
    auto selected = create_value(live_values);
    EXPECT_EQ(live_values, Count(1));
    const auto increment = [](ResultValue& value) { value.increment(); };

    const auto ignore = [](ResultError) {};

    selected.visit(increment, ignore);

    const auto read = [](const ResultValue& value) { return value.get(); };

    const auto rejected = [](ResultError) { return S32(0); };

    const auto& observed = selected;
    EXPECT_EQ(observed.visit(read, rejected), S32(42));
  }

  EXPECT_EQ(live_values, Count(0));
}

VALIDATION_TEST(CoreStorageResult, copies_and_moves) {
  Count live_values = 0;
  {
    auto first = create_value(live_values);
    Storage::Result<ResultValue, ResultError> copied(first);
    Storage::Result<ResultValue, ResultError> moved(Data::take(copied));
    EXPECT_EQ(live_values, Count(3));

    const auto increment = [](ResultValue& value) { value.increment(); };

    const auto ignore = [](ResultError) {};

    moved.visit(increment, ignore);

    const auto read = [](const ResultValue& value) { return value.get(); };

    const auto rejected = [](ResultError) { return S32(0); };

    EXPECT_EQ(first.visit(read, rejected), S32(41));
    EXPECT_EQ(moved.visit(read, rejected), S32(42));
  }

  EXPECT_EQ(live_values, Count(0));
}

VALIDATION_TEST(CoreStorageResult, switches_state) {
  Count live_values = 0;
  {
    auto selected = create_value(live_values);
    EXPECT_EQ(live_values, Count(1));
    selected = ResultError::Rejected;
    EXPECT_EQ(live_values, Count(0));

    const auto unexpected = [](const ResultValue&) { return False; };

    const auto rejected = [](ResultError error) { return Bool(error == ResultError::Rejected); };

    EXPECT(selected.visit(unexpected, rejected));

    const auto valid = [](const ResultValue& value) { return Bool(value.get() == S32(41)); };

    const auto invalid = [](ResultError) { return False; };

    selected = create_value(live_values);
    EXPECT_EQ(live_values, Count(1));
    EXPECT(selected.visit(valid, invalid));

    auto copied = create_value(live_values);
    selected = copied;
    EXPECT_EQ(live_values, Count(2));
    EXPECT(selected.visit(valid, invalid));
  }

  EXPECT_EQ(live_values, Count(0));
}

static_assert(!__is_constructible(Storage::Result<S32, ResultError>));
static_assert(__is_constructible(Storage::Result<S32, ResultError>, S32));
static_assert(__is_constructible(Storage::Result<S32, ResultError>, ResultError));
static_assert(!__is_constructible(Storage::Result<S32&, ResultError>, S32&&));
static_assert(__is_constructible(Storage::Result<const S64&, ResultError>, S64&));
static_assert(__is_constructible(
    Storage::Result<const Container::Bytes<Allocator::Thread>&, ResultError>,
    Thread::Bytes&));
static_assert(!__is_constructible(Storage::Result<const S64&, ResultError>, U8&));
static_assert(!__is_constructible(Storage::Result<const S64&, ResultError>, S64&&));
static_assert(
    !__is_constructible(Storage::Result<const View::Bytes&, ResultError>, Thread::Bytes&));
static_assert(__is_constructible(Storage::Result<const S64&, U8>, U8&));
static_assert(!__is_constructible(Storage::Result<const S64&, U32>, U8&));
static_assert(!__is_trivially_destructible(ResultValue));
static_assert(__is_trivially_destructible(Storage::Result<S32, ResultError>));
static_assert(__is_constructible(Storage::Result<ResultValue, ResultError>, ResultValue&&));
static_assert(
    __is_constructible(Storage::Result<MoveOnlyValue<U8>, ResultError>, MoveOnlyValue<U8>&&));
static_assert(!__is_constructible(
    Storage::Result<MoveOnlyValue<U8>, ResultError>,
    const Storage::Result<MoveOnlyValue<U8>, ResultError>&));
static_assert(SupportedResultError<OwnedResultError>);
static_assert(SupportedResultError<Thread::Bytes>);
static_assert(!__is_trivially_destructible(Storage::Result<S32, Thread::Bytes>));

VALIDATION_TEST(CoreStorageResult, owned_error) {
  Count live_errors = 0;

  {
    Storage::Result<S32, ResultValue> selected(ResultValue(41, live_errors));
    Storage::Result<S32, ResultValue> copied(selected);
    Storage::Result<S32, ResultValue> moved(Data::take(copied));
    EXPECT_EQ(live_errors, Count(3));

    const auto unexpected = [&](S32) { EXPECT(False); };

    const auto inspect = [&](const ResultValue& error) { EXPECT_EQ(error.get(), S32(41)); };

    moved.visit(unexpected, inspect);
    selected = S32(42);
    EXPECT_EQ(live_errors, Count(2));
    selected = moved;
    EXPECT_EQ(live_errors, Count(3));
    selected = Data::take(moved);
    EXPECT_EQ(live_errors, Count(3));
  }

  EXPECT_EQ(live_errors, Count(0));
}

VALIDATION_TEST(CoreStorageResult, owned_alternatives) {
  Count live_values = 0;
  TrackedValue::Counts errors;

  {
    Storage::Result<ResultValue, TrackedValue> selected(ResultValue(41, live_values));
    selected = TrackedValue(7, errors);
    EXPECT_EQ(live_values, Count(0));
    EXPECT_EQ(errors.constructions - errors.destructions, Count(1));

    selected = ResultValue(42, live_values);
    EXPECT_EQ(live_values, Count(1));
    EXPECT_EQ(errors.constructions, errors.destructions);
    selected = TrackedValue(8, errors);
    EXPECT_EQ(live_values, Count(0));
  }

  EXPECT_EQ(errors.constructions, errors.destructions);
}

VALIDATION_TEST(CoreStorageResult, error_bytes) {
  Storage::Result<S32, Thread::Bytes> selected(Thread::Bytes("owned"_view));
  const auto unexpected = [&](S32) { EXPECT(False); };

  const auto extend = [](Thread::Bytes& error) { error.concat(" error"_view); };

  selected.visit(unexpected, extend);

  auto moved = Data::take(selected);
  const auto inspect = [&](const Thread::Bytes& error) {
    EXPECT_TEXT(error.get_view(), "owned error"_view);
  };

  moved.visit(unexpected, inspect);
}
