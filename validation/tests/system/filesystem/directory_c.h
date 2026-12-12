// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_VALIDATION_SYSTEM_FILESYSTEM_DIRECTORY_C_H
#define PERIMORTEM_VALIDATION_SYSTEM_FILESYSTEM_DIRECTORY_C_H

#include "perimortem/system/abi/filesystem/view/path.h"

C_LINKAGE U32 perimortem_validation_directory_list(perimortem_filesystem_view_path path);
C_LINKAGE U32 perimortem_validation_directory_null(perimortem_filesystem_view_path path);
C_LINKAGE U32 perimortem_validation_directory_rename(
    perimortem_filesystem_view_path source,
    perimortem_filesystem_view_path destination);
C_LINKAGE U32 perimortem_validation_entry_inspect(
    perimortem_filesystem_view_path path,
    perimortem_filesystem_view_path missing,
    U32 missing_code);

#endif
