// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/serialization/stream/textual.hpp"

#include "perimortem/core/storage/bytes.hpp"
#include "perimortem/core/writer/textual.hpp"
#include "perimortem/memory/managed/bytes.hpp"
#include "perimortem/memory/thread/bytes.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Memory;
using namespace Perimortem::Serialization;

template <typename storage_type, typename value_type>
static auto write(storage_type& storage, value_type value) -> Bool {
  // Format in scratch storage so a rejected Real leaves the destination allocation alone.
  Storage::Bytes<32> scratch;
  Writer::Textual writer(scratch.get_access());

  writer << value;
  if (!writer.is_valid()) {
    return False;
  }

  storage.concat(writer);
  return True;
}

template <typename storage_type>
auto Stream::Textual<storage_type>::operator<<(Bool flag) -> Textual& {
  valid_state = valid_state && write(storage, flag);
  return *this;
}

template <typename storage_type>
auto Stream::Textual<storage_type>::operator<<(U8 value) -> Textual& {
  valid_state = valid_state && write(storage, value);
  return *this;
}

template <typename storage_type>
auto Stream::Textual<storage_type>::operator<<(U16 value) -> Textual& {
  valid_state = valid_state && write(storage, value);
  return *this;
}

template <typename storage_type>
auto Stream::Textual<storage_type>::operator<<(U32 value) -> Textual& {
  valid_state = valid_state && write(storage, value);
  return *this;
}

template <typename storage_type>
auto Stream::Textual<storage_type>::operator<<(U64 value) -> Textual& {
  valid_state = valid_state && write(storage, value);
  return *this;
}

template <typename storage_type>
auto Stream::Textual<storage_type>::operator<<(S8 value) -> Textual& {
  valid_state = valid_state && write(storage, value);
  return *this;
}

template <typename storage_type>
auto Stream::Textual<storage_type>::operator<<(S16 value) -> Textual& {
  valid_state = valid_state && write(storage, value);
  return *this;
}

template <typename storage_type>
auto Stream::Textual<storage_type>::operator<<(S32 value) -> Textual& {
  valid_state = valid_state && write(storage, value);
  return *this;
}

template <typename storage_type>
auto Stream::Textual<storage_type>::operator<<(S64 value) -> Textual& {
  valid_state = valid_state && write(storage, value);
  return *this;
}

template <typename storage_type>
auto Stream::Textual<storage_type>::operator<<(R32 value) -> Textual& {
  valid_state = valid_state && write(storage, value);
  return *this;
}

template <typename storage_type>
auto Stream::Textual<storage_type>::operator<<(R64 value) -> Textual& {
  valid_state = valid_state && write(storage, value);
  return *this;
}

template <typename storage_type>
auto Stream::Textual<storage_type>::operator<<(View::Bytes raw) -> Textual& {
  if (valid_state) {
    storage.concat(raw);
  }

  return *this;
}

// The operator definitions live here. Each supported storage variant needs an exported
// instantiation for consumers that link the shared library.
template class EXPORTED(PERIMORTEM) Stream::Textual<Thread::Bytes>;
template class EXPORTED(PERIMORTEM) Stream::Textual<Managed::Bytes>;
