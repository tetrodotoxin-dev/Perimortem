// # Tetrodotoxin
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/memory/compile/object.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Memory;

// These allocations exist during constant evaluation. Keeping the checks there
// makes a leak, dangling access or repeated destruction a compiler error.
static consteval auto empty_object() -> bool {
  Compile::Object<S32> empty;
  Compile::Object<S32> copy(empty);
  Compile::Object<S32> replaced(7);
  replaced = empty;
  return !copy.get_view().get_data() && !replaced.get_view().get_data();
}

static_assert(
    empty_object(),

    "Copying an empty Object preserves absence");

static consteval auto copy_object() -> bool {
  Compile::Object<S32> source(42);
  Compile::Object<S32> copy(source);
  *copy.get_access().get_data() = 7;

  auto& self = source;
  source = self;
  source = Data::take(self);
  return *source.get_view().get_data() == 42 &&
         *copy.get_access().get_data() == 7;
}

static_assert(
    copy_object(),

    "Copies are independent and self assignment preserves ownership");

// Compiled records can point into these allocations. Moving Object must
// transfer the allocation rather than copy its value into a new one.
static consteval auto move_object() -> bool {
  Compile::Object<S32> source(42);
  const S32* retained = source.get_view().get_data();
  Compile::Object<S32> moved(Data::take(source));
  Compile::Object<S32> destination(7);
  destination = Data::take(moved);
  moved = Compile::Object<S32>(9);
  source = Compile::Object<S32>(3);
  return destination.get_view().get_data() == retained && *retained == 42 &&
         *moved.get_view().get_data() == 9 &&
         *source.get_view().get_data() == 3;
}

static_assert(
    move_object(),

    "Moving an Object preserves its pointee and leaves a reusable donor");
