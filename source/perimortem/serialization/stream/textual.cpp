// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/serialization/stream/textual.hpp"

#include "perimortem/core/data.hpp"
#include "perimortem/core/storage/bytes.hpp"
#include "perimortem/core/writer/textual.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Memory;
using namespace Perimortem::Serialization;

static auto append(Container::Resizable<Access::Bytes> output, View::Bytes text) -> Bool {
  const Count length = text.get_size();
  if (length == 0) {
    return True;
  }

  const Count size = output.get_size();
  if (size > Count::max || length > Count::max - size) {
    return False;
  }

  const Count required_size = size + length;
  const auto write = [&](Access::Bytes storage) {
    if (storage.get_size() != required_size) {
      return False;
    }

    Data::copy(storage.get_data() + size, text.get_data(), length);
    return True;
  };

  const auto unavailable = [] { return False; };

  return output.resize(required_size).visit(write, unavailable);
}

template <typename value_type>
static auto write(Container::Resizable<Access::Bytes> output, Bool& valid, value_type value)
    -> void {
  if (!valid) {
    return;
  }

  // Format in scratch storage so a rejected Real leaves the destination allocation alone.
  Storage::Bytes<32> scratch;
  Writer::Textual writer(scratch.get_access());

  writer << value;
  if (!writer.is_valid()) {
    valid = False;
    return;
  }

  valid = append(output, writer);
}

auto Stream::Textual::operator<<(Bool flag) -> Textual& {
  write(output, valid_state, flag);
  return *this;
}

auto Stream::Textual::operator<<(U8 value) -> Textual& {
  write(output, valid_state, value);
  return *this;
}

auto Stream::Textual::operator<<(U16 value) -> Textual& {
  write(output, valid_state, value);
  return *this;
}

auto Stream::Textual::operator<<(U32 value) -> Textual& {
  write(output, valid_state, value);
  return *this;
}

auto Stream::Textual::operator<<(U64 value) -> Textual& {
  write(output, valid_state, value);
  return *this;
}

auto Stream::Textual::operator<<(S8 value) -> Textual& {
  write(output, valid_state, value);
  return *this;
}

auto Stream::Textual::operator<<(S16 value) -> Textual& {
  write(output, valid_state, value);
  return *this;
}

auto Stream::Textual::operator<<(S32 value) -> Textual& {
  write(output, valid_state, value);
  return *this;
}

auto Stream::Textual::operator<<(S64 value) -> Textual& {
  write(output, valid_state, value);
  return *this;
}

auto Stream::Textual::operator<<(R32 value) -> Textual& {
  write(output, valid_state, value);
  return *this;
}

auto Stream::Textual::operator<<(R64 value) -> Textual& {
  write(output, valid_state, value);
  return *this;
}

auto Stream::Textual::operator<<(View::Bytes raw) -> Textual& {
  if (valid_state) {
    valid_state = append(output, raw);
  }

  return *this;
}
