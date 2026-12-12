// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_VALIDATION_SYSTEM_PROCESS_LIBRARY_C_H
#define PERIMORTEM_VALIDATION_SYSTEM_PROCESS_LIBRARY_C_H

#include "perimortem/system/abi/filesystem/view/path.h"

C_LINKAGE U32 perimortem_validation_library(
    perimortem_filesystem_view_path path,
    perimortem_view_bytes symbol);

C_LINKAGE U32 perimortem_validation_library_missing(perimortem_filesystem_view_path path);

#endif
