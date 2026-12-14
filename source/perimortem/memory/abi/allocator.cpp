// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/memory/abi/allocator.h"

#include "perimortem/core/data.hpp"
#include "perimortem/core/math/scalar.hpp"
#include "perimortem/memory/abi/allocator/arena.h"
#include "perimortem/memory/allocator/arena.hpp"
#include "perimortem/memory/allocator/bibliotheca.hpp"
#include "perimortem/memory/allocator/global.hpp"
#include "perimortem/memory/allocator/limits.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Memory;

// Overaligned blocks carry the original address before the aligned range. Ordinary allocations pass
// through without padding or another memory read on release.
static auto padded_size(U64 requested, U64 alignment, U64 native_alignment) -> U64 {
  if (alignment <= native_alignment) {
    return requested;
  }

  const U64 overhead = alignment - 1 + sizeof(U8*);
  return requested > Count::max - overhead ? U64(Count::max) : requested + overhead;
}

static auto align_block(Allocation<U8> block, U64 alignment, U64 native_alignment, U64* capacity)
    -> U8* {
  U8* data = block.get_data();
  *capacity = block.get_capacity();
  if (alignment <= native_alignment) {
    return data;
  }

  const U64 address = Data::bit_cast<CppSize>(data);
  const Count padding = (U64(0) - (address + sizeof(U8*))) & (alignment - 1);
  const Count offset = sizeof(U8*) + padding;
  U8* aligned = data + offset;
  Data::copy(aligned - sizeof(U8*), &data);
  *capacity -= offset;
  return aligned;
}

static auto original_block(U8* data, U64 alignment, U64 native_alignment) -> U8* {
  if (alignment <= native_alignment) {
    return data;
  }

  U8* original;
  Data::copy(Data::cast<U8>(&original), data - sizeof(U8*), sizeof(U8*));
  return original;
}

auto perimortem_allocator_global() -> perimortem_allocator {
  const auto allocate = [](void*, U64 requested, U64 alignment, U64* capacity) -> U8* {
    constexpr U64 native_alignment = Allocator::Global::allocation_alignment;
    const auto block =
        Allocator::Global::allocate(padded_size(requested, alignment, native_alignment));
    return align_block(block, alignment, native_alignment, capacity);
  };

  const auto release = [](void*, U8* data, U64, U64 alignment) {
    Allocator::Global::release(
        original_block(data, alignment, Allocator::Global::allocation_alignment));
  };

  return perimortem_allocator(nullptr, allocate, release, nullptr, nullptr);
}

auto perimortem_allocator_thread() -> perimortem_allocator {
  const auto allocate = [](void*, U64 requested, U64 alignment, U64* capacity) -> U8* {
    constexpr U64 native_alignment = Allocator::Bibliotheca::allocation_alignment;
    const auto block =
        Allocator::Bibliotheca::check_out(padded_size(requested, alignment, native_alignment));
    return align_block(block, alignment, native_alignment, capacity);
  };

  const auto release = [](void*, U8* data, U64, U64 alignment) {
    Allocator::Bibliotheca::remit(
        original_block(data, alignment, Allocator::Bibliotheca::allocation_alignment));
  };

  const auto growth = [](void*, U64, U64 required, U64) -> U64 {
    return Math::Scalar::max(Count(required), Allocator::smallest_block_size);
  };

  return perimortem_allocator(nullptr, allocate, release, growth, nullptr);
}

auto perimortem_allocator_arena() -> perimortem_allocator {
  const auto allocate = [](void* context, U64 requested, U64 alignment, U64* capacity) -> U8* {
    constexpr U64 native_alignment = Allocator::Arena::arena_alignment;
    auto block = Data::cast<Allocator::Arena>(context)->allocate(
        padded_size(requested, alignment, native_alignment));
    return align_block(
        Allocation<U8>(block.get_data(), block.get_size()), alignment, native_alignment, capacity);
  };

  const auto release = [](void*, U8*, U64, U64) {};

  const auto destroy = [](void* context) {
    perimortem_arena_destroy(Data::cast<perimortem_arena>(context));
  };

  return perimortem_allocator(perimortem_arena_create(), allocate, release, nullptr, destroy);
}

auto perimortem_allocator_destroy(perimortem_allocator* allocator) -> void {
  if (!allocator) {
    return;
  }

  const auto destroy = allocator->destroy;
  void* context = allocator->context;
  *allocator = perimortem_allocator();
  if (destroy) {
    destroy(context);
  }
}
