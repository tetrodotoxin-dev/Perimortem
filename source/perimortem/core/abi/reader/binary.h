// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_CORE_READER_BINARY_H
#define PERIMORTEM_CORE_READER_BINARY_H

#include "perimortem/core/abi/byte_order.h"
#include "perimortem/core/abi/storage/option.h"
#include "perimortem/core/abi/view/bytes.h"

// A Binary Reader decodes packed scalars in the selected byte order. The caller keeps the source
// accessible while reading and using returned Views. Copies share the source and advance their
// cursors independently. Each read returns an optional value. A failed read preserves the cursor so
// another read can start at the same byte.
typedef struct perimortem_binary_reader {
  perimortem_view_bytes source;
  ABI_CONTRACT(Count, U64) location;
  U8 order;
} perimortem_binary_reader;

C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_binary_reader perimortem_binary_reader_create(perimortem_view_bytes source, U8 order);

// An offset at or beyond the source size leaves no bytes available to read.
C_LINKAGE EXPORTED(PERIMORTEM) void perimortem_binary_reader_set_location(
    perimortem_binary_reader* reader,
    ABI_CONTRACT(Count, U64) location);

C_LINKAGE EXPORTED(PERIMORTEM) ABI_CONTRACT(Count, U64)
    perimortem_binary_reader_get_location(const perimortem_binary_reader* reader);

C_LINKAGE EXPORTED(PERIMORTEM) ABI_CONTRACT(Count, U64)
    perimortem_binary_reader_get_size(const perimortem_binary_reader* reader);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_binary_reader_has_content(const perimortem_binary_reader* reader);

C_LINKAGE EXPORTED(PERIMORTEM) void perimortem_binary_reader_reset(
    perimortem_binary_reader* reader);

// Scalars consume exactly their encoded width. A byte range shares the source storage and can be
// present with size zero.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_option_u8 perimortem_binary_reader_read_u8(perimortem_binary_reader* reader);

C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_option_u16 perimortem_binary_reader_read_u16(perimortem_binary_reader* reader);

C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_option_u32 perimortem_binary_reader_read_u32(perimortem_binary_reader* reader);

C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_option_u64 perimortem_binary_reader_read_u64(perimortem_binary_reader* reader);

C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_option_s8 perimortem_binary_reader_read_s8(perimortem_binary_reader* reader);

C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_option_s16 perimortem_binary_reader_read_s16(perimortem_binary_reader* reader);

C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_option_s32 perimortem_binary_reader_read_s32(perimortem_binary_reader* reader);

C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_option_s64 perimortem_binary_reader_read_s64(perimortem_binary_reader* reader);

C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_option_r32 perimortem_binary_reader_read_r32(perimortem_binary_reader* reader);

C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_option_r64 perimortem_binary_reader_read_r64(perimortem_binary_reader* reader);

C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_option_view_bytes perimortem_binary_reader_read_bytes(
    perimortem_binary_reader* reader,
    ABI_CONTRACT(Count, U64) size);

#endif
