// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_CORE_MATH_SCALAR_H
#define PERIMORTEM_CORE_MATH_SCALAR_H

#include "toolchain/toolchain.h"

// Returns the number of bits needed to represent value, with zero requiring no bits.
C_LINKAGE EXPORTED(PERIMORTEM)
U64 perimortem_scalar_bit_width(U64 value);

C_LINKAGE EXPORTED(PERIMORTEM)
R64 perimortem_scalar_sqrt(R64 value);
C_LINKAGE EXPORTED(PERIMORTEM)
R64 perimortem_scalar_floor(R64 value);
C_LINKAGE EXPORTED(PERIMORTEM)
R64 perimortem_scalar_ceil(R64 value);

#endif
