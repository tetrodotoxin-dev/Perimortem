// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/memory/allocator/arena.hpp"

#include "toolchain/validation/test.hpp"

#include "perimortem/memory/allocator/bibliotheca.hpp"
#include "validation/tests/memory/arena_c.h"

using namespace Perimortem::Core;
using namespace Perimortem::Memory;
using namespace Toolchain::Validation;

static Harness Arena = {
  .name = "Memory::Allocator::Arena",
};

static_assert(!__is_constructible(Allocator::Arena, Allocator::Arena&&));

VALIDATION_TEST(Arena, c_abi) {
  const Count before = Allocator::Bibliotheca::allocated_memory();
  EXPECT_EQ(perimortem_validation_arena(), U32(0));
  EXPECT_EQ(Allocator::Bibliotheca::allocated_memory(), before);
}

class FactoryValue {
 public:
  FactoryValue(const FactoryValue&) = delete;
  FactoryValue(FactoryValue&&) = delete;

  static auto create(Allocator::Arena& arena, U32 value, Bool selected) -> FactoryValue& {
    auto factory = [=]() { return FactoryValue(value, selected); };

    return arena.construct_from<FactoryValue>(factory);
  }

  constexpr auto get_value() const -> U32 { return value; }

  constexpr auto is_selected() const -> Bool { return selected; }

 private:
  constexpr FactoryValue(U32 value, Bool selected) : value(value), selected(selected) {}

  U32 value;
  Bool selected;
};

static_assert(!__is_constructible(FactoryValue, U32, Bool));
static_assert(!__is_constructible(FactoryValue, const FactoryValue&));
static_assert(!__is_constructible(FactoryValue, FactoryValue&&));

class ArenaValue {
 public:
  constexpr ArenaValue() = default;
  constexpr ArenaValue(U32 value) : value(value) {}

  constexpr ArenaValue(const ArenaValue&) = default;
  constexpr ArenaValue(ArenaValue&& source) : value(source.value) { source.value = 0; }

  constexpr auto get_value() const -> U32 { return value; }

 private:
  U32 value = 1;
};

VALIDATION_TEST(Arena, first_page) {
  const Count initial = Allocator::Bibliotheca::allocated_memory();
  Allocator::Arena arena;
  const Count payload = Allocator::Arena::page_size - Allocator::Arena::arena_alignment;
  const auto empty = arena.allocate(0);
  auto first = arena.allocate(payload);
  EXPECT_EQ(first.get_size(), payload);
  EXPECT(empty.is_empty());
  EXPECT_EQ(empty.get_data(), first.get_data());
  EXPECT_EQ(Allocator::Bibliotheca::allocated_memory() - initial, Allocator::Arena::page_size);

  arena.reset();

  auto reused = arena.allocate(payload);
  EXPECT_EQ(reused.get_data(), first.get_data());
}

VALIDATION_TEST(Arena, empty_after_full_page) {
  Allocator::Arena arena;
  const Count payload = Allocator::Arena::page_size - Allocator::Arena::arena_alignment;
  arena.allocate(payload);

  const Count requests = Allocator::Bibliotheca::check_out_requests();
  const auto empty = arena.allocate(0);
  const auto next = arena.allocate(1);
  EXPECT(empty.is_empty());
  EXPECT_EQ(empty.get_data(), next.get_data());
  EXPECT_EQ(Allocator::Bibliotheca::check_out_requests(), requests + 1);
}

VALIDATION_TEST(Arena, reserve) {
  class RequiredValue {
   public:
    constexpr RequiredValue(U32 value) : value(value) {}

    constexpr auto get_value() const -> U32 { return value; }

   private:
    U32 value;
  };

  Allocator::Arena arena;
  U32& scalar = arena.reserve<U32>();
  auto values = arena.reserve<RequiredValue>(2);
  auto* value_data = values.get_data();

  scalar = 7;

  value_data[0] = RequiredValue(1);
  value_data[1] = RequiredValue(2);

  EXPECT_EQ(scalar, U32(7));
  EXPECT_EQ(values.get_size(), Count(2));
  EXPECT_EQ(value_data[0].get_value(), U32(1));
  EXPECT_EQ(value_data[1].get_value(), U32(2));
}

VALIDATION_TEST(Arena, owner_factory) {
  Allocator::Arena arena;

  FactoryValue& value = FactoryValue::create(arena, 42, True);

  EXPECT_EQ(value.get_value(), U32(42));
  EXPECT(value.is_selected());
}

VALIDATION_TEST(Arena, construct) {
  Allocator::Arena arena;
  ArenaValue source(42);

  ArenaValue& defaulted = arena.construct<ArenaValue>();
  ArenaValue& copied = arena.construct<ArenaValue>(source);
  ArenaValue& moved = arena.construct<ArenaValue>(Data::take(source));

  EXPECT_EQ(defaulted.get_value(), U32(1));
  EXPECT_EQ(copied.get_value(), U32(42));
  EXPECT_EQ(moved.get_value(), U32(42));
  EXPECT_EQ(source.get_value(), U32(0));
}
