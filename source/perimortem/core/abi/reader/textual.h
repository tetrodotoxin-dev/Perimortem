// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_CORE_READER_TEXTUAL_H
#define PERIMORTEM_CORE_READER_TEXTUAL_H

#include "perimortem/core/abi/storage/option.h"
#include "perimortem/core/abi/view/bytes.h"

// A Textual Reader decodes bytes, flags and numbers from a byte View without allocating. The caller
// keeps the source accessible while reading. Copies share the source and advance their cursors
// independently.
//
// A cursor at the source size marks ordinary exhaustion. A failed read returns zero and clears the
// cursor to None. Reads from that state return zero until the caller selects a valid location. Pass
// the address of a reader created by this API or a copy of that record.
typedef struct perimortem_textual_reader {
  perimortem_view_bytes source;
  perimortem_option_count location;
} perimortem_textual_reader;

C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_textual_reader perimortem_textual_reader_create(perimortem_view_bytes source);

// Moves the cursor to a byte offset. An offset beyond the source size clears the cursor.
C_LINKAGE EXPORTED(PERIMORTEM) void perimortem_textual_reader_set_location(
    perimortem_textual_reader* reader,
    ABI_CONTRACT(Count, U64) location);

C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_option_count perimortem_textual_reader_get_location(
    const perimortem_textual_reader* reader);

C_LINKAGE EXPORTED(PERIMORTEM) ABI_CONTRACT(Count, U64)
    perimortem_textual_reader_get_size(const perimortem_textual_reader* reader);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_textual_reader_is_valid(const perimortem_textual_reader* reader);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_textual_reader_has_content(const perimortem_textual_reader* reader);

C_LINKAGE EXPORTED(PERIMORTEM) void perimortem_textual_reader_reset(
    perimortem_textual_reader* reader);

// Reads the next byte exactly. The flag and number reads skip leading JSON whitespace before
// consuming their longest accepted prefix.
C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_textual_reader_read_byte(perimortem_textual_reader* reader);

// Flags accept `true` and `false` with either case for the first letter. Unsigned numbers accept
// radices from two through sixteen. Signed numbers and reals use decimal with an optional minus
// sign. Reals use fixed notation.
C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_textual_reader_read_flag(perimortem_textual_reader* reader);

C_LINKAGE EXPORTED(PERIMORTEM)
U64 perimortem_textual_reader_read_unsigned(perimortem_textual_reader* reader, U8 radix);

C_LINKAGE EXPORTED(PERIMORTEM)
S64 perimortem_textual_reader_read_signed(perimortem_textual_reader* reader);

C_LINKAGE EXPORTED(PERIMORTEM)
R32 perimortem_textual_reader_read_r32(perimortem_textual_reader* reader);
C_LINKAGE EXPORTED(PERIMORTEM)
R64 perimortem_textual_reader_read_r64(perimortem_textual_reader* reader);

#endif
