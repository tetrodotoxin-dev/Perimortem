// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_VALIDATION_SERIALIZATION_CODECS_C_H
#define PERIMORTEM_VALIDATION_SERIALIZATION_CODECS_C_H

#include "toolchain/toolchain.h"

C_LINKAGE U32 perimortem_validation_base64(void);
C_LINKAGE U32 perimortem_validation_utf8(void);
C_LINKAGE U32 perimortem_validation_uuid_text(void);
C_LINKAGE U32 perimortem_validation_version(void);
C_LINKAGE U32 perimortem_validation_streams(void);
C_LINKAGE U32 perimortem_validation_json(void);
C_LINKAGE U32 perimortem_validation_png(void);

#endif
