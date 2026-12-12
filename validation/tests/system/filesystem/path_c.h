// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_VALIDATION_FILESYSTEM_PATH_C_H
#define PERIMORTEM_VALIDATION_FILESYSTEM_PATH_C_H

#include "perimortem/system/abi/filesystem/path.h"

C_LINKAGE U32 perimortem_validation_path_c(perimortem_filesystem_view_path path);
C_LINKAGE U32 perimortem_validation_path_owners(perimortem_arena* arena);

#endif
