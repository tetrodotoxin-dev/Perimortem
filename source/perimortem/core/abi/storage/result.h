// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_CORE_STORAGE_RESULT_H
#define PERIMORTEM_CORE_STORAGE_RESULT_H

#include "toolchain/toolchain.h"

// Declares a Result record for an API that already defines its outcome tags. The U8 kind field
// identifies which union member the caller may read.
#define PERIMORTEM_DECLARE_RESULT_RECORD(record, value_type, error_type) \
  typedef struct record {                                                \
    union {                                                              \
      value_type value;                                                  \
      error_type error;                                                  \
    };                                                                   \
    U8 kind;                                                             \
  } record

// Declares a Result record and the API's named tags. Supply enum entries whose values fit in U8.
#define PERIMORTEM_DECLARE_RESULT(record, value_type, error_type, ...) \
  enum record##_kind{__VA_ARGS__};                                     \
  PERIMORTEM_DECLARE_RESULT_RECORD(record, value_type, error_type)

#endif
