// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_SERIALIZATION_FORMATS_PNG_H
#define PERIMORTEM_SERIALIZATION_FORMATS_PNG_H

#include "perimortem/core/abi/view/matrix.h"
#include "perimortem/memory/abi/container/resizable.h"

// Decodes into tightly packed RGBA8 rows. The returned axes are width and height. Both are zero on
// failure. Use separate storage for the source and destination. A late decode error clears output
// after pixel storage has been acquired.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_matrix_size_2d perimortem_png_decode(
    perimortem_view_bytes source,
    perimortem_resizable_bytes output);

// Encodes exactly four bytes per pixel. Success replaces the destination with the complete PNG.
// Invalid input, compression failure or refused storage returns None.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_option_view_bytes perimortem_png_encode(
    perimortem_matrix_size_2d dimensions,
    perimortem_view_bytes pixels,
    perimortem_resizable_bytes output);

#endif
