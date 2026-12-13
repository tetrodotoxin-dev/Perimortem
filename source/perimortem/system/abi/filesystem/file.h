// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_SYSTEM_FILESYSTEM_FILE_H
#define PERIMORTEM_SYSTEM_FILESYSTEM_FILE_H

#include "perimortem/memory/abi/container/resizable.h"
#include "perimortem/system/abi/filesystem/view/path.h"

// Reads a seekable file into caller storage. The View stays valid until that storage changes. An
// empty file returns a present empty View. Keep the Path separate from output. Failure returns
// None. After a transfer or closure failure, File requests a zero size to clear the output.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_option_view_bytes perimortem_filesystem_file_read(
    perimortem_filesystem_view_path path,
    perimortem_resizable_bytes output);

// Creates or truncates the file and writes all supplied bytes. An empty View truncates the file.
// Returns one after the stream closes successfully. A failed transfer can leave partial content.
C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_filesystem_file_write(
    perimortem_view_bytes data,
    perimortem_filesystem_view_path path);

// Writes at the end of the file, creating it if missing. Returns one after successful closure.
C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_filesystem_file_append(
    perimortem_view_bytes data,
    perimortem_filesystem_view_path path);

// Copies file contents. The source is read completely before opening the destination, so a read
// failure preserves the destination and copying onto the same path is valid.
C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_filesystem_file_copy(
    perimortem_filesystem_view_path source,
    perimortem_filesystem_view_path destination);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_filesystem_file_remove(perimortem_filesystem_view_path path);

#endif
