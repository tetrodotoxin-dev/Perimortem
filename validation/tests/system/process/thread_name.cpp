// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/system/process/thread.hpp"

#ifdef TOOLCHAIN_WINDOWS

#include <processthreadsapi.h>
#include <windef.h>

// LocalFree releases the name returned by GetThreadDescription.
#include <winbase.h>

#endif

#include "toolchain/validation/test.hpp"

#include "perimortem/core/data.hpp"
#include "perimortem/core/view/null_terminated.hpp"
#include "perimortem/memory/thread/bytes.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Memory;
using namespace Perimortem::System;
using namespace Toolchain::Validation;

#ifdef TOOLCHAIN_WINDOWS

static Harness SystemThreadName = {.name = "System::Process::Thread::Name"};

struct NameObservation {
  Bool matched = False;
  Bool released = False;
};

static auto inspect_name(void* context) -> void {
  auto& observation = *Data::cast<NameObservation>(context);
  PWSTR name = nullptr;
  const auto status = GetThreadDescription(GetCurrentThread(), &name);
  if (status < 0) {
    return;
  }

  Count size = 0;
  Bool matched = True;
  while (size < 255 && name[size] != 0) {
    matched = matched && name[size] == 'a';
    ++size;
  }

  observation.matched = matched && size == 254;
  observation.released = LocalFree(name) == nullptr;
}

VALIDATION_TEST(SystemThreadName, prefix) {

  // The emoji crosses the 255 byte debugger bound. The native name must retain
  // the complete ASCII prefix rather than losing the name to invalid UTF-8.
  Thread::Bytes name;
  name.append('a', 254);
  name.concat("\xf0\x9f\x90\xa1"_view);

  NameObservation observation;
  auto started = Process::Thread::start(name.get_view(), inspect_name, &observation);
  const auto join = [](Process::Thread& thread) { thread.join(); };

  const auto failed = [&](Process::Thread::StartFailure) { EXPECT(False); };

  started.visit(join, failed);
  EXPECT(observation.matched);
  EXPECT(observation.released);
}

#endif
