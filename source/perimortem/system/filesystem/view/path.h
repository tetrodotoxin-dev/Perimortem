// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_SYSTEM_FILESYSTEM_VIEW_PATH_H
#define PERIMORTEM_SYSTEM_FILESYSTEM_VIEW_PATH_H

#include "perimortem/core/access/bytes.h"
#include "perimortem/core/view/bytes.h"

// Path identifies a validated absolute native UTF-8 location. The byte count
// excludes the null terminator, which must exist immediately after the range.
// Copying the record shares its storage. An empty record reports failure.
typedef struct perimortem_filesystem_view_path {
  perimortem_view_bytes native;
} perimortem_filesystem_view_path;

// Writes the longest matching portable anchor spelling with '/' separators.
// Output excludes a terminator and must not overlap the Path. Insufficient
// space or an unavailable anchor returns an empty range and changes no bytes.
// Equal matches prefer temp, home, work, exec, then root. Matching compares
// native bytes at component boundaries without querying the filesystem, so
// encoding preserves spelling rather than resolving links or filename case.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_view_bytes perimortem_filesystem_view_path_encode(
    perimortem_filesystem_view_path path,
    perimortem_access_bytes destination);

// Returns the final component including its extension. Filesystem roots have
// no final component, so their returned byte range is empty.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_view_bytes perimortem_filesystem_view_path_get_name(
    perimortem_filesystem_view_path path);

// Returns the suffix after the final period inside the name. A period at
// either boundary does not establish an extension.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_view_bytes perimortem_filesystem_view_path_get_extension(
    perimortem_filesystem_view_path path);

#endif
