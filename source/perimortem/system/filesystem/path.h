// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_SYSTEM_FILESYSTEM_PATH_H
#define PERIMORTEM_SYSTEM_FILESYSTEM_PATH_H

#include "perimortem/system/filesystem/view/path.h"

// Preparation resolves a native base and validates a relative suffix before
// callers reserve output storage. The base uses native UTF-8 separators, while
// the suffix retains its input separators until writing. Both ranges must stay
// accessible until writing finishes. An empty root reports rejected input.
typedef struct perimortem_filesystem_path_parts {
  perimortem_view_bytes root;
  perimortem_view_bytes suffix;
} perimortem_filesystem_path_parts;

// Resolves a portable anchor and validates the suffix. The returned ranges let
// callers choose output storage before the native spelling is written.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_filesystem_path_parts perimortem_filesystem_path_prepare(
    perimortem_view_bytes source);

// Validates an append against an existing Path. Leading and trailing suffix
// separators are ignored, and an empty suffix preserves the current location.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_filesystem_path_parts perimortem_filesystem_path_prepare_append(
    perimortem_filesystem_view_path path,
    perimortem_view_bytes suffix);

// Writes validated parts into caller storage, including the terminator. Space
// for root.size + suffix.size + 2 bytes always suffices. Failure leaves output
// unchanged. Output may start at root.data, with the suffix inside that root or
// already at its final output position. Other overlap is unsupported. Callers
// use prepared parts or establish the same native base and suffix invariants.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_filesystem_view_path perimortem_filesystem_path_write(
    perimortem_filesystem_path_parts parts,
    perimortem_access_bytes destination);

// Removes components from a validated native path in writable storage, whose
// extent includes its terminator. Root is idempotent and Count(-1) selects it
// directly. The returned record references the same storage at its new length.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_filesystem_view_path perimortem_filesystem_path_detach(
    perimortem_access_bytes storage,
    Count layers);

#endif
