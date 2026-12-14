// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#define TOOLCHAIN_PRIVATE_HEADER 1

#include "toolchain/toolchain.hpp"

namespace Perimortem::Memory::Allocator {
inline constexpr Count smallest_block_size = 64;

// A 4 GB block would leave no room for slab metadata in the Wasm32 address space. The largest size
// class there is 2 GB. Native hosts use 32 GB.
inline constexpr Count largest_block_radix = sizeof(CppSize) == 4 ? 31 : 35;
inline constexpr Count largest_block_size = Count(1) << largest_block_radix;

}  // namespace Perimortem::Memory::Allocator
