// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_SERIALIZATION_FORMATS_VERSION_H
#define PERIMORTEM_SERIALIZATION_FORMATS_VERSION_H

#include "perimortem/core/abi/access/bytes.h"
#include "perimortem/core/abi/view/bytes.h"

// A version uses the SemVer 2.0.0 release form with three U16 components and no suffix.
typedef struct perimortem_version {
  U16 major;
  U16 minor;
  U16 patch;
} perimortem_version;

typedef struct perimortem_option_version {
  perimortem_version value;
  U8 present;
} perimortem_option_version;

enum { PERIMORTEM_VERSION_MAX_SERIALIZED_SIZE = 17 };

// Parses the complete byte range. The presence flag distinguishes failure from `0.0.0`.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_option_version perimortem_version_parse(perimortem_view_bytes source);

// Writes the release spelling without a null terminator. If the destination is too small, returns
// None and leaves the destination intact.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_option_view_bytes perimortem_version_serialize(
    perimortem_version source,
    perimortem_access_bytes destination);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_version_equal(perimortem_version left, perimortem_version right);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_version_less(perimortem_version left, perimortem_version right);

#endif
