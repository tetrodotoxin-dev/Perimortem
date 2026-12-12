// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/core/abi/identity/uuid.h"

#include "perimortem/core/identity/uuid.hpp"

using namespace Perimortem::Core;

static constexpr auto from_abi(perimortem_uuid uuid) -> Identity::Uuid {
  return Identity::Uuid(uuid.high, uuid.low);
}

static constexpr auto to_abi(Identity::Uuid uuid) -> perimortem_uuid {
  const auto words = uuid.get_value();
  return perimortem_uuid(words.high, words.low);
}

auto perimortem_uuid_create(U64 high, U64 low) -> perimortem_uuid {
  return to_abi(Identity::Uuid(high, low));
}

auto perimortem_uuid_get_value(perimortem_uuid uuid) -> perimortem_uuid {
  return to_abi(from_abi(uuid));
}

auto perimortem_uuid_is_set(perimortem_uuid uuid) -> U8 {
  return from_abi(uuid).is_set().value;
}

auto perimortem_uuid_equal(perimortem_uuid left, perimortem_uuid right) -> U8 {
  const auto equal = from_abi(left) == from_abi(right);
  return equal.value;
}

auto perimortem_uuid_not_equal(perimortem_uuid left, perimortem_uuid right) -> U8 {
  const auto different = from_abi(left) != from_abi(right);
  return different.value;
}

auto perimortem_uuid_less(perimortem_uuid left, perimortem_uuid right) -> U8 {
  const auto less = from_abi(left) < from_abi(right);
  return less.value;
}
