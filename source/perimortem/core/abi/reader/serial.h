// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_CORE_READER_SERIAL_H
#define PERIMORTEM_CORE_READER_SERIAL_H

#include "perimortem/core/abi/storage/option.h"
#include "perimortem/core/abi/view/bytes.h"

// A Serial Reader decodes integer and blob fields from Perimortem's Serial format. The caller keeps
// the source accessible while reading and using returned Views. Copies share the source and advance
// their cursors independently. Each read returns an optional value. A failed read preserves the
// cursor so another read can start at the same byte.
typedef struct perimortem_serial_reader {
  perimortem_view_bytes source;
  ABI_CONTRACT(Count, U64) location;
} perimortem_serial_reader;

// The blob size selects the field's representation. A present size selects a View of the source,
// and None selects a signed integer. The outer flag signals a successful read.
typedef struct perimortem_serial_value {
  perimortem_option_count blob_size;
  union {
    const U8* blob;
    S64 integer;
  };
} perimortem_serial_value;

typedef struct perimortem_option_serial_value {
  perimortem_serial_value value;
  U8 present;
} perimortem_option_serial_value;

C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_serial_reader perimortem_serial_reader_create(perimortem_view_bytes source);

// An offset at or beyond the source size leaves no bytes available to read.
C_LINKAGE EXPORTED(PERIMORTEM) void perimortem_serial_reader_set_location(
    perimortem_serial_reader* reader,
    ABI_CONTRACT(Count, U64) location);

C_LINKAGE EXPORTED(PERIMORTEM) ABI_CONTRACT(Count, U64)
    perimortem_serial_reader_get_location(const perimortem_serial_reader* reader);

C_LINKAGE EXPORTED(PERIMORTEM) ABI_CONTRACT(Count, U64)
    perimortem_serial_reader_get_size(const perimortem_serial_reader* reader);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_serial_reader_has_content(const perimortem_serial_reader* reader);

C_LINKAGE EXPORTED(PERIMORTEM) void perimortem_serial_reader_reset(
    perimortem_serial_reader* reader);

// A typed read of the other field kind returns None and leaves that field available for retry.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_option_serial_value perimortem_serial_reader_read(perimortem_serial_reader* reader);

C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_option_s64 perimortem_serial_reader_read_value(perimortem_serial_reader* reader);

C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_option_view_bytes perimortem_serial_reader_read_blob(perimortem_serial_reader* reader);

#endif
