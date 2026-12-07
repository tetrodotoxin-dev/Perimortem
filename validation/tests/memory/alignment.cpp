// # Tetrodotoxin
// Copyright (c) 2023-present Matt Kaes and contributors

#include "toolchain/validation/test.hpp"

#include "perimortem/core/data.hpp"
#include "perimortem/memory/allocator/arena.hpp"
#include "perimortem/memory/allocator/bibliotheca.hpp"
#include "perimortem/memory/global/map.hpp"
#include "perimortem/memory/global/set.hpp"
#include "perimortem/memory/global/vector.hpp"
#include "perimortem/memory/managed/map.hpp"
#include "perimortem/memory/managed/set.hpp"
#include "perimortem/memory/managed/vector.hpp"
#include "perimortem/memory/thread/map.hpp"
#include "perimortem/memory/thread/set.hpp"
#include "perimortem/memory/thread/vector.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Memory;
using namespace Toolchain::Validation;

static Harness Alignment = {.name = "Memory::Alignment"};

// A scalar identity makes alignment checks independent of payload complexity.
// The member's alignment also applies to the complete stored value.
template <Count alignment>
struct AlignedStorageValue {
  alignas(alignment) U64 value = 0;
  constexpr auto hash() const -> U64 { return value; }
  constexpr auto operator==(const AlignedStorageValue& other) const -> Bool {
    return value == other.value;
  }
};

template <
    Count alignment,
    typename vector_type,
    typename map_type,
    typename set_type>
static auto exercise_alignment(
    vector_type& values,
    map_type& mapping,
    set_type& keys,
    Test::TestResult& result) -> void {
  using Value = AlignedStorageValue<alignment>;
  const auto check_address = [&](const Value& value) {
    const CppSize address = Data::bit_cast<CppSize>(&value);
    EXPECT_EQ(address % alignment, CppSize(0));
  };

  for (U32 index = 0; index < 65; ++index) {
    values.insert(Value{index});
    EXPECT(mapping.insert(index, Value{index}));
    EXPECT(keys.insert(Value{index}));
  }

  for (Count index = 0; index < values.get_size(); ++index) {
    EXPECT_EQ(values.get_access().get_data()[index].value, U64(index));
    check_address(values.get_access().get_data()[index]);
  }

  auto copied = values;
  EXPECT(copied.get_access().get_data() != values.get_view().get_data());
  for (Count index = 0; index < copied.get_size(); ++index) {
    check_address(copied.get_access().get_data()[index]);
  }

  const auto check_entry = [&](const U32& key, const Value& value) {
    EXPECT_EQ(value.value, U64(key));
    check_address(value);
  };

  mapping.visit(check_entry);

  auto copied_mapping = mapping;
  copied_mapping.visit(check_entry);
  EXPECT(mapping.assign(0, Value{65}));

  const auto check_replaced = [&](const Value& value) {
    EXPECT_EQ(value.value, U64(65));
    check_address(value);
  };

  const auto missing = [&] { EXPECT(False); };
  mapping.find(0).visit(check_replaced, missing);

  auto moved_keys = Data::take(keys);
  EXPECT(keys.is_empty());
  moved_keys.visit(check_address);
  for (U32 index = 0; index < 65; ++index) {
    EXPECT(moved_keys.contains(Value{index}));
  }
}

template <Count alignment>
static auto check_alignment(Test::TestResult& result) -> void {
  using Value = AlignedStorageValue<alignment>;
  {
    Thread::Vector<Value> values;
    Thread::Map<U32, Value> mapping;
    Thread::Set<Value> keys;
    exercise_alignment<alignment>(values, mapping, keys, result);
  }

  {
    Global::Vector<Value> values;
    Global::Map<U32, Value> mapping;
    Global::Set<Value> keys;
    exercise_alignment<alignment>(values, mapping, keys, result);
  }

  {
    Allocator::Arena arena;
    Managed::Vector<Value> values(arena);
    Managed::Map<U32, Value> mapping(arena);
    Managed::Set<Value> keys(arena);
    exercise_alignment<alignment>(values, mapping, keys, result);
  }
}

VALIDATION_TEST(Alignment, extended) {
  const Count allocated = Allocator::Bibliotheca::allocated_memory();
  check_alignment<32>(result);
  check_alignment<64>(result);
  check_alignment<256>(result);
  EXPECT_EQ(Allocator::Bibliotheca::allocated_memory(), allocated);
}

VALIDATION_TEST(Alignment, reuse) {
  auto first = Allocator::Bibliotheca::check_out(1);
  auto second = Allocator::Bibliotheca::check_out(1);
  EXPECT(first.get_data() != second.get_data());
  EXPECT_EQ(Data::bit_cast<CppSize>(first.get_data()) % 16, CppSize(0));
  EXPECT_EQ(
      Allocator::Bibliotheca::reservation_count(first.get_data()), Count(1));
  EXPECT_EQ(Allocator::Bibliotheca::reserve(first.get_data()), Count(1));
  EXPECT_EQ(Allocator::Bibliotheca::remit(first.get_data()), Count(1));
  EXPECT_EQ(Allocator::Bibliotheca::remit(first.get_data()), Count(0));
  EXPECT_EQ(Allocator::Bibliotheca::remit(second.get_data()), Count(0));

  auto reused = Allocator::Bibliotheca::check_out(1);
  EXPECT_EQ(
      Allocator::Bibliotheca::reservation_count(reused.get_data()), Count(1));
  EXPECT_EQ(Allocator::Bibliotheca::remit(reused.get_data()), Count(0));
}
