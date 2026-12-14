// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_CORE_WRITER_BINARY_H
#define PERIMORTEM_CORE_WRITER_BINARY_H

#include "perimortem/core/abi/access/bytes.h"
#include "perimortem/core/abi/byte_order.h"
#include "perimortem/core/abi/view/vector.h"

// A Binary Writer appends packed scalars and vectors in the selected byte order. The caller
// supplies writable storage that stays accessible while the writer or its Views are in use. Copies
// share the destination and advance their cursors independently.
//
// Writes return one on success. A write that cannot fit invalidates the writer and returns zero.
// The cursor and destination retain their previous contents on failure. Later writes return zero.
typedef struct perimortem_binary_writer {
  perimortem_access_bytes destination;
  ABI_CONTRACT(Count, U64) location;
  U8 valid;
  U8 order;
} perimortem_binary_writer;

// Selects the byte order for all writes. A missing destination or unknown order creates an invalid
// writer.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_binary_writer perimortem_binary_writer_create(
    perimortem_access_bytes destination,
    U8 order);

// Clamps the byte offset to the destination size. An invalid writer stays invalid.
C_LINKAGE EXPORTED(PERIMORTEM) void perimortem_binary_writer_set_location(
    perimortem_binary_writer* writer,
    ABI_CONTRACT(Count, U64) location);

C_LINKAGE EXPORTED(PERIMORTEM) ABI_CONTRACT(Count, U64)
    perimortem_binary_writer_get_location(const perimortem_binary_writer* writer);

C_LINKAGE EXPORTED(PERIMORTEM) ABI_CONTRACT(Count, U64)
    perimortem_binary_writer_get_size(const perimortem_binary_writer* writer);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_binary_writer_is_valid(const perimortem_binary_writer* writer);

// Returns the prefix through the current cursor as a View into the destination.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_view_bytes perimortem_binary_writer_get_view(const perimortem_binary_writer* writer);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_binary_writer_write_u8(perimortem_binary_writer* writer, U8 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_binary_writer_write_u16(perimortem_binary_writer* writer, U16 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_binary_writer_write_u32(perimortem_binary_writer* writer, U32 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_binary_writer_write_u64(perimortem_binary_writer* writer, U64 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_binary_writer_write_s8(perimortem_binary_writer* writer, S8 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_binary_writer_write_s16(perimortem_binary_writer* writer, S16 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_binary_writer_write_s32(perimortem_binary_writer* writer, S32 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_binary_writer_write_s64(perimortem_binary_writer* writer, S64 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_binary_writer_write_r32(perimortem_binary_writer* writer, R32 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_binary_writer_write_r64(perimortem_binary_writer* writer, R64 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_binary_writer_write_bytes(
    perimortem_binary_writer* writer,
    perimortem_view_bytes value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_binary_writer_write_vector_u8(
    perimortem_binary_writer* writer,
    perimortem_view_vector_u8 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_binary_writer_write_vector_u16(
    perimortem_binary_writer* writer,
    perimortem_view_vector_u16 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_binary_writer_write_vector_u32(
    perimortem_binary_writer* writer,
    perimortem_view_vector_u32 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_binary_writer_write_vector_u64(
    perimortem_binary_writer* writer,
    perimortem_view_vector_u64 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_binary_writer_write_vector_s8(
    perimortem_binary_writer* writer,
    perimortem_view_vector_s8 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_binary_writer_write_vector_s16(
    perimortem_binary_writer* writer,
    perimortem_view_vector_s16 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_binary_writer_write_vector_s32(
    perimortem_binary_writer* writer,
    perimortem_view_vector_s32 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_binary_writer_write_vector_s64(
    perimortem_binary_writer* writer,
    perimortem_view_vector_s64 value);

#endif
