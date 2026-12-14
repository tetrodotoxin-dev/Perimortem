// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_CORE_READER_TEXTUAL_H
#define PERIMORTEM_CORE_READER_TEXTUAL_H

#include "perimortem/core/abi/storage/option.h"
#include "perimortem/core/abi/view/bytes.h"

// A Textual Reader decodes bytes, flags and numbers in fixed notation. The caller keeps the source
// accessible while reading. Copies share the source and advance their cursors independently. Each
// read returns an optional value. A failed read preserves the cursor so another read can start at
// the same byte.
typedef struct perimortem_textual_reader {
  perimortem_view_bytes source;
  ABI_CONTRACT(Count, U64) location;
} perimortem_textual_reader;

C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_textual_reader perimortem_textual_reader_create(perimortem_view_bytes source);

// An offset at or beyond the source size leaves no bytes available to read.
C_LINKAGE EXPORTED(PERIMORTEM) void perimortem_textual_reader_set_location(
    perimortem_textual_reader* reader,
    ABI_CONTRACT(Count, U64) location);

C_LINKAGE EXPORTED(PERIMORTEM) ABI_CONTRACT(Count, U64)
    perimortem_textual_reader_get_location(const perimortem_textual_reader* reader);

C_LINKAGE EXPORTED(PERIMORTEM) ABI_CONTRACT(Count, U64)
    perimortem_textual_reader_get_size(const perimortem_textual_reader* reader);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_textual_reader_has_content(const perimortem_textual_reader* reader);

C_LINKAGE EXPORTED(PERIMORTEM) void perimortem_textual_reader_reset(
    perimortem_textual_reader* reader);

// The byte read consumes one byte exactly. Flag and number reads skip leading JSON whitespace.
// Flags accept either case for the first letter. Unsigned reads accept radices two through sixteen.
// Signed and real reads use decimal with an optional leading minus sign.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_option_u8 perimortem_textual_reader_read_byte(perimortem_textual_reader* reader);

C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_option_u8 perimortem_textual_reader_read_flag(perimortem_textual_reader* reader);

C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_option_u64 perimortem_textual_reader_read_unsigned(
    perimortem_textual_reader* reader,
    U8 radix);

C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_option_s64 perimortem_textual_reader_read_signed(perimortem_textual_reader* reader);

C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_option_r32 perimortem_textual_reader_read_r32(perimortem_textual_reader* reader);

C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_option_r64 perimortem_textual_reader_read_r64(perimortem_textual_reader* reader);

#endif
