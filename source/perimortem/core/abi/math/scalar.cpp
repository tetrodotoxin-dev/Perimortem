// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/core/abi/math/scalar.h"

#include "perimortem/core/math/scalar.hpp"

using namespace Perimortem::Core;

auto perimortem_scalar_bit_width(U64 value) -> U64 {
  return Math::Scalar::bit_width(value);
}

auto perimortem_scalar_sqrt(R64 value) -> R64 {
  return Math::Scalar::sqrt(value);
}

auto perimortem_scalar_floor(R64 value) -> R64 {
  return Math::Scalar::floor(value);
}

auto perimortem_scalar_ceil(R64 value) -> R64 {
  return Math::Scalar::ceil(value);
}
