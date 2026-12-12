// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_SYSTEM_RANDOM_H
#define PERIMORTEM_SYSTEM_RANDOM_H

#include "perimortem/core/abi/identity/uuid.h"

// Advances the calling thread's Philox stream for simulations and identifiers. Values from this
// stream lack the unpredictability required for secrets.
C_LINKAGE EXPORTED(PERIMORTEM)
U64 perimortem_random_generate(void);

C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_uuid perimortem_random_generate_uuid_v4(void);

// Version 7 identifiers encode Unix milliseconds. Calls within one millisecond remain randomly
// ordered.
C_LINKAGE EXPORTED(PERIMORTEM)
perimortem_uuid perimortem_random_generate_uuid_v7(void);

#endif
