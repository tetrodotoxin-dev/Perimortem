// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_SERIALIZATION_FORMATS_JSON_H
#define PERIMORTEM_SERIALIZATION_FORMATS_JSON_H

#include "perimortem/core/abi/view/bytes.h"
#include "perimortem/memory/abi/container/resizable.h"

// A value refers to one node in a validated JSON buffer. Keep the buffer unchanged while using its
// values or string Views. After moving or copying the bytes, open them at their new address. A null
// handle means a failed open or a missing child. JSON null has its own value kind. Pass null or a
// handle returned by this API.
typedef const struct perimortem_json_record* perimortem_json_value;

enum perimortem_json_kind {
  PERIMORTEM_JSON_NULL = 0,
  PERIMORTEM_JSON_BOOLEAN = 1,
  PERIMORTEM_JSON_INTEGER = 2,
  PERIMORTEM_JSON_REAL = 3,
  PERIMORTEM_JSON_STRING = 4,
  PERIMORTEM_JSON_ARRAY = 5,
  PERIMORTEM_JSON_OBJECT = 6,
  PERIMORTEM_JSON_MISSING = 7,
};

// Write into separate storage from the input. Success replaces the destination and returns its
// written extent. An invalid input or a refused resize returns None.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_option_view_bytes perimortem_json_compile(
    perimortem_view_bytes source,
    perimortem_resizable_bytes output);

C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_json_value perimortem_json_open(perimortem_view_bytes bytes);

C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_option_view_bytes perimortem_json_format(
    perimortem_json_value root,
    perimortem_resizable_bytes output);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_json_get_kind(perimortem_json_value value);

C_LINKAGE EXPORTED(PERIMORTEM) ABI_CONTRACT(Count, U64)
    perimortem_json_get_size(perimortem_json_value value);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_json_get_boolean(perimortem_json_value value);

C_LINKAGE EXPORTED(PERIMORTEM)
S64 perimortem_json_get_integer(perimortem_json_value value);

C_LINKAGE EXPORTED(PERIMORTEM)
R64 perimortem_json_get_real(perimortem_json_value value);

C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_view_bytes perimortem_json_get_string(perimortem_json_value value);

C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_json_value perimortem_json_get_element(
    perimortem_json_value value,
    ABI_CONTRACT(Count, U64) index);

C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_json_value perimortem_json_get_member(
    perimortem_json_value value,
    perimortem_view_bytes name);

C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_json_value perimortem_json_get_member_at(
    perimortem_json_value value,
    ABI_CONTRACT(Count, U64) index);

C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_option_view_bytes perimortem_json_get_name(
    perimortem_json_value value,
    ABI_CONTRACT(Count, U64) index);

#endif
