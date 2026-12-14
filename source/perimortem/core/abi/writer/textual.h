// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_CORE_WRITER_TEXTUAL_H
#define PERIMORTEM_CORE_WRITER_TEXTUAL_H

#include "perimortem/core/abi/access/bytes.h"

// A Textual Writer appends characters, decimal numbers, flags and byte ranges. The caller supplies
// writable storage that stays accessible while the writer or its Views are in use. Copies share the
// destination and advance their cursors independently.
//
// Writes return one on success. A write that cannot fit invalidates the writer and returns zero.
// Real formatting may leave a partial prefix. Later writes return zero.
typedef struct perimortem_textual_writer {
  perimortem_access_bytes destination;
  ABI_CONTRACT(Count, U64) location;
  U8 valid;
} perimortem_textual_writer;

C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_textual_writer perimortem_textual_writer_create(perimortem_access_bytes destination);

// Clamps the byte offset to the destination size. An invalid writer stays invalid.
C_LINKAGE EXPORTED(PERIMORTEM) void perimortem_textual_writer_set_location(
    perimortem_textual_writer* writer,
    ABI_CONTRACT(Count, U64) location);

C_LINKAGE EXPORTED(PERIMORTEM) ABI_CONTRACT(Count, U64)
    perimortem_textual_writer_get_location(const perimortem_textual_writer* writer);

C_LINKAGE EXPORTED(PERIMORTEM) ABI_CONTRACT(Count, U64)
    perimortem_textual_writer_get_size(const perimortem_textual_writer* writer);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_textual_writer_is_valid(const perimortem_textual_writer* writer);

// Returns the prefix through the current cursor as a View into the destination.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_view_bytes perimortem_textual_writer_get_view(const perimortem_textual_writer* writer);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_textual_writer_write_character(perimortem_textual_writer* writer, U8 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_textual_writer_write_flag(perimortem_textual_writer* writer, U8 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_textual_writer_write_u8(perimortem_textual_writer* writer, U8 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_textual_writer_write_u16(perimortem_textual_writer* writer, U16 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_textual_writer_write_u32(perimortem_textual_writer* writer, U32 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_textual_writer_write_u64(perimortem_textual_writer* writer, U64 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_textual_writer_write_s8(perimortem_textual_writer* writer, S8 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_textual_writer_write_s16(perimortem_textual_writer* writer, S16 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_textual_writer_write_s32(perimortem_textual_writer* writer, S32 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_textual_writer_write_s64(perimortem_textual_writer* writer, S64 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_textual_writer_write_r32(perimortem_textual_writer* writer, R32 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_textual_writer_write_r64(perimortem_textual_writer* writer, R64 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_textual_writer_write_bytes(
    perimortem_textual_writer* writer,
    perimortem_view_bytes value);

#endif
