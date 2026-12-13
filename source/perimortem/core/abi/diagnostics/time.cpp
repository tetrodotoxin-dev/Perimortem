// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/core/abi/diagnostics/time.h"

#include "perimortem/core/diagnostics/time.hpp"

using namespace Perimortem::Core;

auto perimortem_time_now() -> U64 {
  return Diagnostics::Time::now().get_nanoseconds();
}

auto perimortem_time_boot() -> U64 {
  return Diagnostics::Time::boot().get_nanoseconds();
}

auto perimortem_time_measure(U64 start, U64 endpoint) -> U64 {
  const auto first = Diagnostics::Time::from_nanoseconds(start);
  const auto last = Diagnostics::Time::from_nanoseconds(endpoint);
  return first.measure(last).convert_to_nanoseconds();
}
