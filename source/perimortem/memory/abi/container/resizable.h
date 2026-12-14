// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_MEMORY_CONTAINER_RESIZABLE_H
#define PERIMORTEM_MEMORY_CONTAINER_RESIZABLE_H

#include "perimortem/core/abi/access/bytes.h"

// Supplies storage through two operations on the same container. Resize preserves the retained
// prefix. Forgetful resize can discard it. A successful operation returns the requested extent.
// Failure returns None and leaves the container unchanged. A successful zero size still has an
// address. Resizing can move the allocation and invalidate earlier ranges.
typedef struct perimortem_resizable_bytes {
  void* context;
  perimortem_option_access_bytes (*resize)(void* context, ABI_CONTRACT(Count, U64) size);
  perimortem_option_access_bytes (*forgetful_resize)(void* context, ABI_CONTRACT(Count, U64) size);
} perimortem_resizable_bytes;

#endif
