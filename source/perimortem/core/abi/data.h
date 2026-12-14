// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_CORE_DATA_H
#define PERIMORTEM_CORE_DATA_H

#include "toolchain/toolchain.h"

// Counts cover bytes and must fit the host size type. The caller supplies ranges accessible for
// that count. A zero count makes no memory access.

// Copies between disjoint ranges and returns destination.
C_LINKAGE EXPORTED(PERIMORTEM) void*
    perimortem_data_copy(void* destination, const void* source, ABI_CONTRACT(Count, U64) count);

// Moves bytes between ranges that may overlap, preserving unread source bytes during the copy.
C_LINKAGE EXPORTED(PERIMORTEM) void*
    perimortem_data_move(void* destination, const void* source, ABI_CONTRACT(Count, U64) count);

C_LINKAGE EXPORTED(PERIMORTEM) void*
    perimortem_data_set(void* destination, U8 value, ABI_CONTRACT(Count, U64) count);

// Reports byte equality across the supplied ranges. Two empty ranges compare equal.
C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_data_compare(const void* left, const void* right, ABI_CONTRACT(Count, U64) count);

#endif
