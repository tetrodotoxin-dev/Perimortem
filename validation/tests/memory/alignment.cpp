// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "toolchain/validation/test.hpp"

#include "perimortem/core/data.hpp"
#include "perimortem/memory/allocator/arena.hpp"
#include "perimortem/memory/allocator/bibliotheca.hpp"
#include "perimortem/memory/allocator/callback.hpp"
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

// A scalar identity makes alignment checks independent of payload complexity. The member's
// alignment also applies to the complete stored value.
template <Count alignment>
struct AlignedStorageValue {
  alignas(alignment) U64 value = 0;
  constexpr auto hash() const -> U64 { return value; }

  constexpr auto operator==(const AlignedStorageValue& other) const -> Bool {
    return value == other.value;
  }
};

template <Count alignment, typename vector_type, typename map_type, typename set_type>
static auto exercise_alignment(
    vector_type& values,
    map_type& mapping,
    set_type& keys,
    Test::TestResult& result) -> void {
  const auto check_address = [&](const AlignedStorageValue<alignment>& value) {
    const CppSize address = Data::bit_cast<CppSize>(&value);
    EXPECT_EQ(address % alignment, CppSize(0));
  };

  for (U32 index = 0; index < 65; ++index) {
    values.insert(AlignedStorageValue<alignment>{index});
    EXPECT(mapping.insert(index, AlignedStorageValue<alignment>{index}));
    EXPECT(keys.insert(AlignedStorageValue<alignment>{index}));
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

  const auto check_entry = [&](const U32& key, const AlignedStorageValue<alignment>& value) {
    EXPECT_EQ(value.value, U64(key));
    check_address(value);
  };

  mapping.visit(check_entry);

  auto copied_mapping = mapping;
  copied_mapping.visit(check_entry);
  EXPECT(mapping.assign(0, AlignedStorageValue<alignment>{65}));

  const auto check_replaced = [&](const AlignedStorageValue<alignment>& value) {
    EXPECT_EQ(value.value, U64(65));
    check_address(value);
  };

  const auto missing = [&] { EXPECT(False); };

  mapping.find(0).visit(check_replaced, missing);

  auto moved_keys = Data::take(keys);
  EXPECT(keys.is_empty());
  moved_keys.visit(check_address);
  for (U32 index = 0; index < 65; ++index) {
    EXPECT(moved_keys.contains(AlignedStorageValue<alignment>{index}));
  }
}

template <Count alignment>
static auto check_alignment(Test::TestResult& result) -> void {
  {
    Thread::Vector<AlignedStorageValue<alignment>> values;
    Thread::Map<U32, AlignedStorageValue<alignment>> mapping;
    Thread::Set<AlignedStorageValue<alignment>> keys;
    exercise_alignment<alignment>(values, mapping, keys, result);
  }

  {
    Global::Vector<AlignedStorageValue<alignment>> values;
    Global::Map<U32, AlignedStorageValue<alignment>> mapping;
    Global::Set<AlignedStorageValue<alignment>> keys;
    exercise_alignment<alignment>(values, mapping, keys, result);
  }

  {
    Allocator::Arena arena;
    Managed::Vector<AlignedStorageValue<alignment>> values(arena);
    Managed::Map<U32, AlignedStorageValue<alignment>> mapping(arena);
    Managed::Set<AlignedStorageValue<alignment>> keys(arena);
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

class CallbackBlocks {
 public:
  auto get_allocator() -> Allocator::Callback<U8> {
    const auto allocate = [](void* context, U64 requested, U64 alignment, U64* capacity) -> U8* {
      auto& blocks = *Data::cast<CallbackBlocks>(context);
      if (alignment != 64 || blocks.allocated >= 2) {
        return nullptr;
      }

      const Bool first = blocks.allocated++ == 0;
      *capacity = first ? sizeof(blocks.first) : sizeof(blocks.second);
      return requested <= *capacity ? (first ? blocks.first : blocks.second) : nullptr;
    };

    const auto release = [](void* context, U8* block, U64 capacity, U64 alignment) {
      auto& blocks = *Data::cast<CallbackBlocks>(context);
      const Bool first = blocks.released++ == 0;
      const U8* expected = first ? blocks.first : blocks.second;
      const Count expected_capacity = first ? sizeof(blocks.first) : sizeof(blocks.second);
      if (block != expected || capacity != expected_capacity || alignment != 64) {
        blocks.valid = False;
      }
    };

    return Allocator::Callback<U8>(this, allocate, release, nullptr);
  }

  auto is_valid() const -> Bool { return valid && allocated == 2 && released == 2; }

 private:
  alignas(64) U8 first[3072];
  alignas(64) U8 second[6144];
  Count allocated = 0;
  Count released = 0;
  Bool valid = True;
};

class CallbackMap : public Container::Map<U32, AlignedStorageValue<64>, Allocator::Callback<U8>> {
 public:
  // Selects the callback provider without allowing the allocator to convert into a table.
  explicit CallbackMap(Allocator::Callback<U8> allocator)
      : Container::Map<U32, AlignedStorageValue<64>, Allocator::Callback<U8>>(allocator) {}
};

class CallbackSet : public Container::Set<AlignedStorageValue<64>, Allocator::Callback<U8>> {
 public:
  // Selects the callback provider without allowing the allocator to convert into a table.
  explicit CallbackSet(Allocator::Callback<U8> allocator)
      : Container::Set<AlignedStorageValue<64>, Allocator::Callback<U8>>(allocator) {}
};

VALIDATION_TEST(Alignment, callback_tables) {
  CallbackBlocks blocks;
  CallbackMap mapping(blocks.get_allocator());
  mapping.ensure_capacity(1);
  mapping.ensure_capacity(17);
  mapping.reset();
  EXPECT(blocks.is_valid());

  CallbackBlocks key_blocks;
  {
    CallbackSet keys(key_blocks.get_allocator());
    keys.ensure_capacity(1);
    keys.ensure_capacity(17);
  }

  EXPECT(key_blocks.is_valid());
}

VALIDATION_TEST(Alignment, reuse) {
  auto first = Allocator::Bibliotheca::check_out(1);
  auto second = Allocator::Bibliotheca::check_out(1);
  EXPECT(first.get_data() != second.get_data());
  EXPECT_EQ(Data::bit_cast<CppSize>(first.get_data()) % 16, CppSize(0));
  EXPECT_EQ(Allocator::Bibliotheca::reservation_count(first.get_data()), Count(1));
  EXPECT_EQ(Allocator::Bibliotheca::reserve(first.get_data()), Count(1));
  EXPECT_EQ(Allocator::Bibliotheca::remit(first.get_data()), Count(1));
  EXPECT_EQ(Allocator::Bibliotheca::remit(first.get_data()), Count(0));
  EXPECT_EQ(Allocator::Bibliotheca::remit(second.get_data()), Count(0));

  auto reused = Allocator::Bibliotheca::check_out(1);
  EXPECT_EQ(Allocator::Bibliotheca::reservation_count(reused.get_data()), Count(1));
  EXPECT_EQ(Allocator::Bibliotheca::remit(reused.get_data()), Count(0));
}
