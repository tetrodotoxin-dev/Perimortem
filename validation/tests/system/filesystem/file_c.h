// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_VALIDATION_SYSTEM_FILESYSTEM_FILE_C_H
#define PERIMORTEM_VALIDATION_SYSTEM_FILESYSTEM_FILE_C_H

#include "perimortem/system/abi/filesystem/view/path.h"

C_LINKAGE U32 perimortem_validation_file_io(
    perimortem_filesystem_view_path source,
    perimortem_filesystem_view_path destination,
    perimortem_view_bytes contents);

#endif
