// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/memory/abi/allocator/arena.h"

#include "perimortem/core/data.hpp"
#include "perimortem/memory/allocator/arena.hpp"
#include "perimortem/memory/allocator/thread.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Memory;

static_assert(Allocator::Arena::arena_alignment == 8);

auto perimortem_arena_create() -> perimortem_arena* {
  const auto block = Allocator::Thread::allocate<Allocator::Arena>(1);
  const auto create = [] { return Allocator::Arena(); };

  void* arena = &Allocator::Thread::construct(block.get_data(), create);
  return Data::cast<perimortem_arena>(arena);
}

auto perimortem_arena_allocate(perimortem_arena* arena, Count size)
    -> perimortem_option_access_bytes {
  if (!arena) {
    return {};
  }

  auto storage = Data::cast<Allocator::Arena>(arena)->allocate(size);
  return perimortem_option_access_bytes(storage.get_data(), storage.get_size());
}

auto perimortem_arena_reset(perimortem_arena* arena) -> void {
  if (arena) {
    Data::cast<Allocator::Arena>(arena)->reset();
  }
}

auto perimortem_arena_destroy(perimortem_arena* arena) -> void {
  const Allocation<Allocator::Arena> block(Data::cast<Allocator::Arena>(arena), 1);
  Allocator::Thread::deallocate(block, 1);
}
