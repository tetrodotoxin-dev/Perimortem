// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_SERIALIZATION_STREAM_TEXTUAL_H
#define PERIMORTEM_SERIALIZATION_STREAM_TEXTUAL_H

#include "perimortem/memory/abi/container/resizable.h"

// Textual appends decimal numbers, lowercase Boolean words and raw bytes at the buffer's end.
// Streams may share a buffer when writes run in sequence. Source ranges must refer to separate
// storage because resize can move the destination. Writes return one on success. A failed write
// preserves the prefix and size and clears validity.
typedef struct perimortem_textual_stream {
  perimortem_resizable_bytes output;
  U8 valid;
} perimortem_textual_stream;

C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_textual_stream perimortem_textual_stream_create(perimortem_resizable_bytes output);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_textual_stream_write_flag(perimortem_textual_stream* stream, U8 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_textual_stream_write_u8(perimortem_textual_stream* stream, U8 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_textual_stream_write_u16(perimortem_textual_stream* stream, U16 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_textual_stream_write_u32(perimortem_textual_stream* stream, U32 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_textual_stream_write_u64(perimortem_textual_stream* stream, U64 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_textual_stream_write_s8(perimortem_textual_stream* stream, S8 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_textual_stream_write_s16(perimortem_textual_stream* stream, S16 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_textual_stream_write_s32(perimortem_textual_stream* stream, S32 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_textual_stream_write_s64(perimortem_textual_stream* stream, S64 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_textual_stream_write_r32(perimortem_textual_stream* stream, R32 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_textual_stream_write_r64(perimortem_textual_stream* stream, R64 value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_textual_stream_write_bytes(
    perimortem_textual_stream* stream,
    perimortem_view_bytes value);

#endif
