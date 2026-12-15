// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_MEMORY_CONTAINER_RESIZABLE_H
#define PERIMORTEM_MEMORY_CONTAINER_RESIZABLE_H

#include "perimortem/core/abi/access/bytes.h"

// Supplies the current extent and writable storage for one container. Resize preserves the retained
// prefix. Forgetful resize can discard it. Both return the requested extent on success, including
// an address for zero size. Failure returns None and leaves the container unchanged. Resizing can
// move the allocation and invalidate earlier ranges. Supply all three callbacks for the same
// container. `get_size` reports its current extent without changing it.
typedef struct perimortem_resizable_bytes {
  void* context;
  perimortem_option_access_bytes (*resize)(void* context, ABI_CONTRACT(Count, U64) size);
  perimortem_option_access_bytes (*forgetful_resize)(void* context, ABI_CONTRACT(Count, U64) size);
  ABI_CONTRACT(Count, U64) (*get_size)(const void* context);
} perimortem_resizable_bytes;

#endif
