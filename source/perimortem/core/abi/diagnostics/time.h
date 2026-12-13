// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#ifndef PERIMORTEM_CORE_DIAGNOSTICS_TIME_H
#define PERIMORTEM_CORE_DIAGNOSTICS_TIME_H

#include "toolchain/toolchain.h"

// Samples the host's monotonic clock in nanoseconds. Use samples from the same run to order events
// or measure elapsed time. Consecutive samples can have the same value.
C_LINKAGE EXPORTED(PERIMORTEM)
U64 perimortem_time_now(void);

// Returns the sample taken when Perimortem initializes, shared by all threads.
C_LINKAGE EXPORTED(PERIMORTEM)
U64 perimortem_time_boot(void);

// Measures the absolute distance in nanoseconds between two samples from the same clock origin.
C_LINKAGE EXPORTED(PERIMORTEM)
U64 perimortem_time_measure(U64 start, U64 endpoint);

#endif
