// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_VALIDATION_CORE_ABI_H
#define PERIMORTEM_VALIDATION_CORE_ABI_H

#include "perimortem/core/abi/access/bytes.h"
#include "perimortem/core/abi/identity/uuid.h"
#include "perimortem/core/abi/view/bytes.h"

C_LINKAGE perimortem_view_bytes perimortem_test_view(const U8* data, ABI_CONTRACT(Count, U64) size);
C_LINKAGE perimortem_access_bytes perimortem_test_access(U8* data, ABI_CONTRACT(Count, U64) size);
C_LINKAGE perimortem_uuid perimortem_test_uuid(U64 high, U64 low);
C_LINKAGE U32 perimortem_test_core_exports(void);
C_LINKAGE U32 perimortem_test_vector_exports(void);
C_LINKAGE U32 perimortem_test_time(U64 expected_boot);
C_LINKAGE void perimortem_test_capture_log(U32* matches);
C_LINKAGE void perimortem_test_clear_log(void);
C_LINKAGE U32 perimortem_test_filter_log(void);
C_LINKAGE void perimortem_test_write_log(void);

#endif
