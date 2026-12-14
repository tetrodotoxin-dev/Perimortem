// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_SYSTEM_PROCESS_ARGS_H
#define PERIMORTEM_SYSTEM_PROCESS_ARGS_H

#include "perimortem/core/abi/view/bytes.h"

typedef struct perimortem_process_args perimortem_process_args;

enum perimortem_process_args_type {
  PERIMORTEM_PROCESS_ARGS_TEXT,
  PERIMORTEM_PROCESS_ARGS_FLAG,
  PERIMORTEM_PROCESS_ARGS_UNSIGNED,
  PERIMORTEM_PROCESS_ARGS_SIGNED,
  PERIMORTEM_PROCESS_ARGS_REAL,
};

// Required is the minimum count. Extra allows that many additional values, or unlimited with -1.
typedef struct perimortem_process_args_rule {
  U8 type;
  ABI_CONTRACT(Count, U64) required;
  S64 extra;
} perimortem_process_args_rule;

typedef struct perimortem_process_args_option {
  perimortem_view_bytes name;
  perimortem_view_bytes description;
  perimortem_process_args_rule rule;
} perimortem_process_args_option;

typedef struct perimortem_process_args_config {
  perimortem_view_bytes summary;
  const perimortem_process_args_option* options;
  ABI_CONTRACT(Count, U64) option_count;
  perimortem_process_args_rule positional;
  perimortem_view_bytes positional_description;
} perimortem_process_args_config;

// Parses the arguments and renders help using the supplied configuration. The first argument gives
// the program name. The inputs can expire after the call. Another thread can query or destroy the
// result after a synchronized handoff. A null input pointer with a nonzero extent returns null.
// Check is_valid for parse errors.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_process_args* perimortem_process_args_create(
    const perimortem_view_bytes* arguments,
    ABI_CONTRACT(Count, U64) argument_count,
    perimortem_process_args_config config);

C_LINKAGE EXPORTED(PERIMORTEM)
U8 perimortem_process_args_is_valid(const perimortem_process_args* args);

C_LINKAGE EXPORTED(PERIMORTEM) ABI_CONTRACT(Count, U64) perimortem_process_args_query_count(
    const perimortem_process_args* args,
    perimortem_view_bytes name);

// Indexes values in the order they appeared. A missing name or index returns None. A supplied empty
// option value returns a present empty View.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_option_view_bytes perimortem_process_args_query(
    const perimortem_process_args* args,
    perimortem_view_bytes name,
    ABI_CONTRACT(Count, U64) index);

C_LINKAGE EXPORTED(PERIMORTEM) ABI_CONTRACT(Count, U64)
    perimortem_process_args_get_positional_count(const perimortem_process_args* args);

// Returns the positional value at the given index. An index beyond the last value returns None.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_option_view_bytes perimortem_process_args_get_positional(
    const perimortem_process_args* args,
    ABI_CONTRACT(Count, U64) index);

// Returns the help rendered during parsing. Destroying Args invalidates the View.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_view_bytes perimortem_process_args_get_help(const perimortem_process_args* args);

// Releases the parsed result and all storage referenced by its Views. Passing null does nothing.
C_LINKAGE EXPORTED(PERIMORTEM) void perimortem_process_args_destroy(perimortem_process_args* args);

#endif
