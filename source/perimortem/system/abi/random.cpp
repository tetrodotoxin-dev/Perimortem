// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/system/abi/random.h"

#include "perimortem/system/random.hpp"

using namespace Perimortem::System;

auto perimortem_random_generate() -> U64 {
  return Random::generate();
}

auto perimortem_random_generate_uuid_v4() -> perimortem_uuid {
  const auto words = Random::generate_uuid_v4().get_value();
  return perimortem_uuid(words.high, words.low);
}

auto perimortem_random_generate_uuid_v7() -> perimortem_uuid {
  const auto words = Random::generate_uuid_v7().get_value();
  return perimortem_uuid(words.high, words.low);
}
