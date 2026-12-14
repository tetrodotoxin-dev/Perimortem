// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/core/abi/data.h"

#include "perimortem/core/data.hpp"

using namespace Perimortem::Core;

auto perimortem_data_copy(void* destination, const void* source, U64 count) -> void* {
  return Data::copy(Data::cast<U8>(destination), Data::cast<U8>(source), count);
}

auto perimortem_data_move(void* destination, const void* source, U64 count) -> void* {
  return Data::move(Data::cast<U8>(destination), Data::cast<U8>(source), count);
}

auto perimortem_data_set(void* destination, U8 value, U64 count) -> void* {
  if (count != 0) {
    Data::set(Data::cast<U8>(destination), value, count);
  }

  return destination;
}

auto perimortem_data_compare(const void* left, const void* right, U64 count) -> U8 {
  if (count == 0) {
    return 1;
  }

  return Data::compare(Data::cast<U8>(left), Data::cast<U8>(right), count).value;
}
