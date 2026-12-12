// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "validation/tests/system/random_c.h"

#include "perimortem/system/abi/random.h"

U8 perimortem_validation_random(void) {
  const U64 first = perimortem_random_generate();
  const U64 second = perimortem_random_generate();
  const perimortem_uuid v4 = perimortem_random_generate_uuid_v4();
  const perimortem_uuid v7 = perimortem_random_generate_uuid_v7();
  return first != second && ((v4.high >> 12) & 15) == 4 && (v4.low >> 62) == 2 &&
         ((v7.high >> 12) & 15) == 7 && (v7.low >> 62) == 2;
}
