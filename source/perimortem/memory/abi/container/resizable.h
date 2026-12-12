// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_MEMORY_CONTAINER_RESIZABLE_H
#define PERIMORTEM_MEMORY_CONTAINER_RESIZABLE_H

#include "perimortem/core/abi/access/bytes.h"

// Supplies storage through two operations on the same container. Resize preserves the retained
// prefix. Forgetful resize can discard it. A successful operation returns the requested extent.
// Failure returns absent Access and leaves the container unchanged. A zero size must be supported.
// A resize can move the allocation and invalidate earlier ranges.
typedef struct perimortem_resizable_bytes {
  void* context;
  perimortem_access_bytes (*resize)(void* context, Count size);
  perimortem_access_bytes (*forgetful_resize)(void* context, Count size);
} perimortem_resizable_bytes;

#endif
