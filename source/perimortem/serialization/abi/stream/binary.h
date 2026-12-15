// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_SERIALIZATION_STREAM_BINARY_H
#define PERIMORTEM_SERIALIZATION_STREAM_BINARY_H

#include "perimortem/core/abi/byte_order.h"
#include "perimortem/core/abi/view/vector.h"
#include "perimortem/memory/abi/container/resizable.h"

// Binary appends packed values in the selected byte order at the buffer's current end. Streams may
// share a buffer when writes run in sequence. Source ranges must refer to separate storage because
// resize can move the destination. Writes return one on success. A failed write preserves the
// prefix and size and clears validity.
typedef struct perimortem_binary_stream {
  perimortem_resizable_bytes output;
  U8 valid;
  U8 order;
} perimortem_binary_stream;

C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_binary_stream perimortem_binary_stream_create(
    perimortem_resizable_bytes output,
    U8 order);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_binary_stream_write_u8(perimortem_binary_stream* stream, U8 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_binary_stream_write_u16(perimortem_binary_stream* stream, U16 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_binary_stream_write_u32(perimortem_binary_stream* stream, U32 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_binary_stream_write_u64(perimortem_binary_stream* stream, U64 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_binary_stream_write_s8(perimortem_binary_stream* stream, S8 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_binary_stream_write_s16(perimortem_binary_stream* stream, S16 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_binary_stream_write_s32(perimortem_binary_stream* stream, S32 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_binary_stream_write_s64(perimortem_binary_stream* stream, S64 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_binary_stream_write_r32(perimortem_binary_stream* stream, R32 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_binary_stream_write_r64(perimortem_binary_stream* stream, R64 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_binary_stream_write_bytes(
    perimortem_binary_stream* stream,
    perimortem_view_bytes value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_binary_stream_write_vector_u8(
    perimortem_binary_stream* stream,
    perimortem_view_vector_u8 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_binary_stream_write_vector_u16(
    perimortem_binary_stream* stream,
    perimortem_view_vector_u16 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_binary_stream_write_vector_u32(
    perimortem_binary_stream* stream,
    perimortem_view_vector_u32 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_binary_stream_write_vector_u64(
    perimortem_binary_stream* stream,
    perimortem_view_vector_u64 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_binary_stream_write_vector_s8(
    perimortem_binary_stream* stream,
    perimortem_view_vector_s8 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_binary_stream_write_vector_s16(
    perimortem_binary_stream* stream,
    perimortem_view_vector_s16 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_binary_stream_write_vector_s32(
    perimortem_binary_stream* stream,
    perimortem_view_vector_s32 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_binary_stream_write_vector_s64(
    perimortem_binary_stream* stream,
    perimortem_view_vector_s64 value);

#endif
