// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_CORE_WRITER_SERIAL_H
#define PERIMORTEM_CORE_WRITER_SERIAL_H

#include "perimortem/core/abi/access/bytes.h"

// A Serial Writer appends signed integers and blobs in Perimortem's Serial format. The caller
// supplies writable storage that stays accessible while the writer or its Views are in use. Copies
// share the destination and advance their cursors independently.
//
// Writes return one on success. A write that cannot fit invalidates the writer and returns zero.
// The cursor and destination retain their previous contents on failure. Later writes return zero.
typedef struct perimortem_serial_writer {
  perimortem_access_bytes destination;
  ABI_CONTRACT(Count, U64) location;
  U8 valid;
} perimortem_serial_writer;

C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_serial_writer perimortem_serial_writer_create(perimortem_access_bytes destination);

// Clamps the byte offset to the destination size. An invalid writer stays invalid.
C_LINKAGE EXPORTED(PERIMORTEM) void perimortem_serial_writer_set_location(
    perimortem_serial_writer* writer,
    ABI_CONTRACT(Count, U64) location);

C_LINKAGE EXPORTED(PERIMORTEM) ABI_CONTRACT(Count, U64)
    perimortem_serial_writer_get_location(const perimortem_serial_writer* writer);

C_LINKAGE EXPORTED(PERIMORTEM) ABI_CONTRACT(Count, U64)
    perimortem_serial_writer_get_size(const perimortem_serial_writer* writer);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_serial_writer_is_valid(const perimortem_serial_writer* writer);

// Returns the prefix through the current cursor as a View into the destination.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_view_bytes perimortem_serial_writer_get_view(const perimortem_serial_writer* writer);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_serial_writer_write_value(perimortem_serial_writer* writer, S64 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_serial_writer_write_blob(
    perimortem_serial_writer* writer,
    perimortem_view_bytes value);

#endif
