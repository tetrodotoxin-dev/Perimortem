// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/serialization/stream/binary.hpp"

#include "perimortem/core/writer/binary.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Memory;
using namespace Perimortem::Serialization;

template <typename value_type>
static auto write(
    Container::Resizable<Access::Bytes> output,
    Data::ByteOrder order,
    Bool& valid,
    value_type value) -> void {
  if (!valid) {
    return;
  }

  Count count = 1;
  Count width = sizeof(value_type);
  if constexpr (requires { typename value_type::data_type; }) {
    count = value.get_size();
    width = sizeof(typename value_type::data_type);
  }

  if (count == 0) {
    return;
  }

  const Count size = output.get_size();
  if (size > Count::max || count > (Count::max - size) / width) {
    valid = False;
    return;
  }

  const Count length = count * width;
  const Count required_size = size + length;
  const auto append = [&](Access::Bytes storage) {
    if (storage.get_size() != required_size) {
      return False;
    }

    const auto tail = storage.slice(size, length);
    if (order == Data::ByteOrder::Native) {
      Writer::Binary<Data::ByteOrder::Native> writer(tail);
      writer << value;
    } else if constexpr (Data::ByteOrder::Native == Data::ByteOrder::Little) {
      Writer::Binary<Data::ByteOrder::Big> writer(tail);
      writer << value;
    } else {
      Writer::Binary<Data::ByteOrder::Little> writer(tail);
      writer << value;
    }

    return True;
  };

  const auto unavailable = [] { return False; };

  valid = output.resize(required_size).visit(append, unavailable);
}

auto Stream::Binary::operator<<(U8 value) -> Binary& {
  write(output, order, valid_state, value);
  return *this;
}

auto Stream::Binary::operator<<(U16 value) -> Binary& {
  write(output, order, valid_state, value);
  return *this;
}

auto Stream::Binary::operator<<(U32 value) -> Binary& {
  write(output, order, valid_state, value);
  return *this;
}

auto Stream::Binary::operator<<(U64 value) -> Binary& {
  write(output, order, valid_state, value);
  return *this;
}

auto Stream::Binary::operator<<(S8 value) -> Binary& {
  write(output, order, valid_state, value);
  return *this;
}

auto Stream::Binary::operator<<(S16 value) -> Binary& {
  write(output, order, valid_state, value);
  return *this;
}

auto Stream::Binary::operator<<(S32 value) -> Binary& {
  write(output, order, valid_state, value);
  return *this;
}

auto Stream::Binary::operator<<(S64 value) -> Binary& {
  write(output, order, valid_state, value);
  return *this;
}

auto Stream::Binary::operator<<(R32 value) -> Binary& {
  write(output, order, valid_state, value);
  return *this;
}

auto Stream::Binary::operator<<(R64 value) -> Binary& {
  write(output, order, valid_state, value);
  return *this;
}

auto Stream::Binary::operator<<(View::Bytes blob) -> Binary& {
  write(output, order, valid_state, blob);
  return *this;
}

auto Stream::Binary::operator<<(View::Vector<U8> blob) -> Binary& {
  write(output, order, valid_state, blob);
  return *this;
}

auto Stream::Binary::operator<<(View::Vector<U16> blob) -> Binary& {
  write(output, order, valid_state, blob);
  return *this;
}

auto Stream::Binary::operator<<(View::Vector<U32> blob) -> Binary& {
  write(output, order, valid_state, blob);
  return *this;
}

auto Stream::Binary::operator<<(View::Vector<U64> blob) -> Binary& {
  write(output, order, valid_state, blob);
  return *this;
}

auto Stream::Binary::operator<<(View::Vector<S8> blob) -> Binary& {
  write(output, order, valid_state, blob);
  return *this;
}

auto Stream::Binary::operator<<(View::Vector<S16> blob) -> Binary& {
  write(output, order, valid_state, blob);
  return *this;
}

auto Stream::Binary::operator<<(View::Vector<S32> blob) -> Binary& {
  write(output, order, valid_state, blob);
  return *this;
}

auto Stream::Binary::operator<<(View::Vector<S64> blob) -> Binary& {
  write(output, order, valid_state, blob);
  return *this;
}
