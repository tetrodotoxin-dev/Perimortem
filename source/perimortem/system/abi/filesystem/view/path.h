// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_SYSTEM_FILESYSTEM_VIEW_PATH_H
#define PERIMORTEM_SYSTEM_FILESYSTEM_VIEW_PATH_H

#include "perimortem/core/abi/access/bytes.h"

// Path identifies a validated absolute native UTF-8 location. The range includes its trailing zero
// and that is the only zero in the range. Copying the record shares its storage. An empty record
// reports failure.
typedef struct perimortem_filesystem_view_path {
  perimortem_view_bytes native;
} perimortem_filesystem_view_path;

// Creates a Path View of a validated absolute native UTF-8 location including its trailing zero.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_filesystem_view_path perimortem_filesystem_view_path_create(
    perimortem_view_bytes native);
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_view_bytes perimortem_filesystem_view_path_get_native(
    perimortem_filesystem_view_path path);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_filesystem_view_path_equal(
    perimortem_filesystem_view_path left,
    perimortem_filesystem_view_path right);

// Finds the root prefix in a native location. The result refers to the supplied bytes.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_view_bytes perimortem_filesystem_view_path_get_root(perimortem_view_bytes native);

// Returns the captured root, temp, home, work or exec location at index 0 through 4. An unavailable
// anchor returns an empty View. Captured bytes remain valid for the process lifetime.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_view_bytes perimortem_filesystem_view_path_get_anchor(U8 index);

// Returns the exact number of bytes encode writes. An empty record returns zero.
C_LINKAGE EXPORTED(PERIMORTEM) ABI_CONTRACT(Count, U64)
    perimortem_filesystem_view_path_calculate_encode_size(perimortem_filesystem_view_path path);

// Writes the longest matching anchor spelling with '/' separators and uses [root]:/ as a fallback.
// Output excludes a terminator and must not overlap the Path. Insufficient space returns None and
// changes no bytes. Equal matches prefer temp, home, work, exec, then root. Matching compares
// native bytes at component boundaries without querying the filesystem, so encoding preserves
// spelling rather than resolving links or filename case.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_option_view_bytes perimortem_filesystem_view_path_encode(
    perimortem_filesystem_view_path path,
    perimortem_access_bytes destination);

// Returns the final component including its extension. Filesystem roots have no final component, so
// their returned byte range is empty.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_view_bytes perimortem_filesystem_view_path_get_name(
    perimortem_filesystem_view_path path);

// Returns the suffix after the final period inside the name. A period at either boundary does not
// establish an extension.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_view_bytes perimortem_filesystem_view_path_get_extension(
    perimortem_filesystem_view_path path);

#endif
