// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "toolchain/validation/test.hpp"

#include "perimortem/core/data.hpp"
#include "perimortem/core/storage/bytes.hpp"
#include "perimortem/core/storage/vector.hpp"
#include "perimortem/core/view/null_terminated.hpp"
#include "perimortem/memory/allocator/bibliotheca.hpp"
#include "perimortem/memory/allocator/heap.hpp"
#include "perimortem/memory/compile/object.hpp"
#include "perimortem/memory/compile/range.hpp"
#include "perimortem/memory/compile/vector.hpp"
#include "perimortem/memory/container/vector.hpp"
#include "perimortem/memory/global/bytes.hpp"
#include "perimortem/memory/global/vector.hpp"
#include "perimortem/memory/managed/bytes.hpp"
#include "perimortem/memory/managed/map.hpp"
#include "perimortem/memory/managed/vector.hpp"
#include "perimortem/memory/thread/bytes.hpp"
#include "perimortem/memory/thread/vector.hpp"
#include "validation/tests/memory/arena_c.h"

using namespace Perimortem::Core;
using namespace Perimortem::Memory;
using namespace Toolchain::Validation;

static Harness Allocators = {.name = "Memory::Allocator"};

VALIDATION_TEST(Allocators, c_vector) {
  const Count before = Allocator::Bibliotheca::allocated_memory();
  EXPECT_EQ(perimortem_validation_vector(), U32(0));
  EXPECT_EQ(Allocator::Bibliotheca::allocated_memory(), before);
}

VALIDATION_TEST(Allocators, large_slab) {
  const Count requested = Count(1) << 26;
  auto block = Allocator::Bibliotheca::check_out(requested);
  EXPECT(block.get_capacity() >= requested);

  U8* data = block.get_data();
  data[0] = 0x12;
  data[block.get_capacity() - 1] = 0x34;
  EXPECT_EQ(data[0], U8(0x12));
  EXPECT_EQ(data[block.get_capacity() - 1], U8(0x34));
  EXPECT_EQ(Allocator::Bibliotheca::remit(data), Count(0));
}

template <typename... types>
static consteval auto hides_raw_data() -> bool {
  return ((!requires(types& source) { source.get_data(); }) && ...);
}

static_assert(hides_raw_data<
              Storage::Bytes<1>,
              Storage::Vector<U32, 1>,
              Global::Bytes,
              Global::Vector<U32>,
              Thread::Bytes,
              Thread::Vector<U32>,
              Managed::Bytes,
              Managed::Vector<U32>,
              Compile::Object<U32>,
              Compile::Range<U32>,
              Compile::Vector<U32>>());

// Counts heap requests without changing the container or shared allocator code.
class CountingAllocator : public Allocator::Heap {
 public:
  struct Counts {
    Count allocations = 0;
    Count releases = 0;
  };

  // Explicit construction prevents a counter from silently becoming an allocator whose operations
  // update that counter.
  explicit CountingAllocator(Counts& counts) : counts(counts) {}

  template <typename type>
  auto allocate(Count count) -> Allocation<type> {
    counts.allocations++;
    return Heap::allocate<type>(count);
  }

  template <typename type>
  auto deallocate(Allocation<type> block, Count count) -> void {
    counts.releases++;
    Heap::deallocate(block, count);
  }

 private:
  Counts& counts;
};

template <typename type>
class CountingVector : public Container::Vector<type, CountingAllocator> {

 public:
  // Explicit construction prevents a counter from silently becoming a Vector that records future
  // allocation requests in that counter.
  explicit CountingVector(CountingAllocator::Counts& counts)
      : Container::Vector<type, CountingAllocator>(CountingAllocator(counts)) {}
};

// Detects destruction of a value sharing an Arena lifetime with nested storage.
class RetainedValue {
 public:
  RetainedValue(Count& destructions, U32 value) : destructions(destructions), value(value) {}

  ~RetainedValue() { destructions++; }

  constexpr auto get_value() const -> U32 { return value; }

 private:
  Count& destructions;
  U32 value;
};

static constexpr Count vector_size = Data::align<alignof(Count)>(sizeof(U32*)) + sizeof(Count) * 2;
static_assert(sizeof(Global::Vector<U32>) == vector_size);
static_assert(sizeof(Thread::Vector<U32>) == vector_size);
static_assert(sizeof(Global::Bytes) == vector_size);
static_assert(sizeof(Thread::Bytes) == vector_size);
static_assert(
    sizeof(Managed::Vector<U32>) == Data::align<alignof(Count)>(vector_size + sizeof(void*)));

// Smaller pointers let Bytes place its Arena reference beside the byte pointer without the padding
// that separates an Allocation from its allocator.
static_assert(
    sizeof(Managed::Bytes) ==
    Data::align<alignof(Count)>(sizeof(void*) + sizeof(U8*)) + sizeof(Count) * 2);

VALIDATION_TEST(Allocators, extension) {
  CountingAllocator::Counts counts;
  {
    CountingVector<U32> values(counts);
    EXPECT(values.get_access().is_empty());
    EXPECT_EQ(counts.allocations, Count(0));

    for (U32 index = 0; index < 100; index++) {
      values.insert(index);
    }

    auto access = values.get_access();
    for (Count index = 0; index < access.get_size(); index++) {
      EXPECT_EQ(access.get_data()[index], U32(index));
    }

    EXPECT_EQ(counts.allocations, Count(3));
    EXPECT_EQ(counts.releases, Count(2));
    values.clear();
    EXPECT_EQ(counts.releases, Count(2));
  }

  EXPECT_EQ(counts.releases, counts.allocations);
}

VALIDATION_TEST(Allocators, mixed_lifetimes) {
  Count destructions = 0;
  Allocator::Arena source;
  Allocator::Arena destination;
  const auto create_value = [&destructions] { return RetainedValue(destructions, 7); };

  auto& value = source.construct_from<RetainedValue>(create_value);
  {
    Managed::Bytes key(source, "key"_view);
    Managed::Map<Managed::Bytes, RetainedValue> values(destination);
    EXPECT(values.insert(key, value));
    EXPECT_EQ(destructions, Count(0));

    values.ensure_capacity(100);
    EXPECT(values.assign(key, value));
    EXPECT_EQ(destructions, Count(0));

    source.reset();

    const auto check_pair = [&](const Managed::Bytes& name, const RetainedValue& stored) {
      EXPECT(name == "key"_view);
      EXPECT_EQ(stored.get_value(), U32(7));
      EXPECT(&name.get_arena() == &destination);
    };

    values.visit(check_pair);
    values.clear();
    values.reset();
  }

  EXPECT_EQ(destructions, Count(0));
}
