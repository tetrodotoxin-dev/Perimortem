// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/serialization/formats/json/compiled.hpp"

#include "perimortem/core/data.hpp"
#include "perimortem/core/storage/bytes.hpp"
#include "perimortem/core/writer/textual.hpp"
#include "perimortem/memory/allocator/arena.hpp"
#include "perimortem/serialization/formats/json/node.hpp"
#include "perimortem/serialization/formats/json/text.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Memory;
using namespace Perimortem::Serialization;

// Nodes store a U64 payload, U32 extent and U32 kind. A string or table payload is the forward byte
// distance from its own record. Object tables store a name record before each child record.
static constexpr auto signature = "PMJSON\x02\x00"_view;
static constexpr Count node_size = 16;
static constexpr Count root_offset = 8;
static constexpr Count header_size = root_offset + node_size;
static constexpr Count member_size = 2 * node_size;
static constexpr Count maximum_size = sizeof(CppSize) == 4 ? Count(U32(-1)) : Count::max;

class Record {
 public:
  U64 payload = 0;
  U32 size = 0;
  Formats::Json::Compiled::Kind kind = Formats::Json::Compiled::Kind::Null;
};

template <typename integer_type>
static auto write_integer(U8* address, integer_type value) -> void {
  const auto encoded = Data::ensure_endian<Data::ByteOrder::Native, Data::ByteOrder::Little>(value);
  Data::copy(address, encoded);
}

static auto write_record(U8* address, Record record) -> void {
  write_integer(address, record.payload);
  write_integer(address + 8, record.size);
  write_integer(address + 12, U32(record.kind));
}

// Measure and write the same layout from the parsed tree. The second walk copies string bytes and
// writes records directly to the caller's buffer.
class JsonPacker {
 public:
  JsonPacker(U8* bytes = nullptr) : bytes(bytes) {}

  auto get_size() const -> Count { return cursor; }

  auto pack(const Formats::Json::Node& root) -> Bool {
    if (!write_value(root, root_offset)) {
      return False;
    }

    if (bytes) {
      Data::copy(bytes, signature.get_data(), signature.get_size());
    }

    return True;
  }

 private:
  auto grow(Count size) -> Bool {
    if (size > maximum_size - cursor) {
      return False;
    }

    cursor += size;
    return True;
  }

  auto write(Count offset, Record record) const -> void {
    if (bytes) {
      write_record(bytes + offset, record);
    }
  }

  auto write_string(View::Bytes text, Count offset) -> Bool {
    const Count start = cursor;
    const Count size = text.get_size();
    if (!grow(size)) {
      return False;
    }

    if (bytes && size != 0) {
      Data::copy(bytes + start, text.get_data(), size);
    }

    write(offset, Record(start - offset, U32(size), Formats::Json::Compiled::Kind::String));
    return True;
  }

  auto write_array(const Formats::Json::Node& value, Count offset) -> Bool {
    const auto children = value.get_array();
    const Count size = children.get_size();
    const Count start = cursor;
    if (!grow(size * node_size)) {
      return False;
    }

    write(offset, Record(start - offset, U32(size), Formats::Json::Compiled::Kind::Array));
    for (Count i = 0; i < size; i++) {
      if (!write_value(children.get_data()[i], start + i * node_size)) {
        return False;
      }
    }

    return True;
  }

  auto write_object(const Formats::Json::Node& value, Count offset) -> Bool {
    const auto members = value.get_object();
    const Count size = members.get_size();
    const Count start = cursor;
    if (!grow(size * member_size)) {
      return False;
    }

    write(offset, Record(start - offset, U32(size), Formats::Json::Compiled::Kind::Object));
    for (Count i = 0; i < size; i++) {
      const auto& member = members.get_data()[i];
      const Count entry = start + i * member_size;
      if (!write_value(member.node, entry + node_size)) {
        return False;
      }

      if (!write_string(member.name, entry)) {
        return False;
      }
    }

    return True;
  }

  auto write_value(const Formats::Json::Node& value, Count offset) -> Bool {
    if (value.is_string()) {
      return write_string(value.get_string(), offset);
    }

    if (value.is_array()) {
      return write_array(value, offset);
    }

    if (value.is_object()) {
      return write_object(value, offset);
    }

    Record record;
    if (value.is_integer()) {
      record = Record(
          Data::bit_cast<U64>(value.get_integer()), 0, Formats::Json::Compiled::Kind::Integer);
    } else if (value.is_real()) {
      record =
          Record(Data::bit_cast<U64>(value.get_real()), 0, Formats::Json::Compiled::Kind::Real);
    } else if (value.is_boolean()) {
      record = Record(U64(value.get_boolean().value), 0, Formats::Json::Compiled::Kind::Boolean);
    }

    write(offset, record);
    return True;
  }

  U8* bytes;
  Count cursor = header_size;
};

class JsonLayout {
 public:
  JsonLayout(View::Bytes bytes) : bytes(bytes) {}

  auto validate() -> Bool {
    const Count size = bytes.get_size();
    if (size < header_size || size > maximum_size || bytes.slice(0, root_offset) != signature) {
      return False;
    }

    return validate_value(root_offset, 0) && cursor == bytes.get_size();
  }

 private:
  auto consume(Count offset, U64 distance, Count size) -> Bool {
    if (distance != cursor - offset || size > bytes.get_size() - cursor) {
      return False;
    }

    cursor += size;
    return True;
  }

  auto validate_value(Count offset, Count depth) -> Bool {
    const U8* data = bytes.get_data() + offset;
    const U64 payload = Data::read<Data::ByteOrder::Little, U64>(data);
    const U32 size = Data::read<Data::ByteOrder::Little, U32>(data + 8);
    const U32 tag = Data::read<Data::ByteOrder::Little, U32>(data + 12);
    if (tag > U32(Formats::Json::Compiled::Kind::Object)) {
      return False;
    }

    switch (Formats::Json::Compiled::Kind(tag)) {
    case Formats::Json::Compiled::Kind::Null:
      return size == 0 && payload == 0;
    case Formats::Json::Compiled::Kind::Boolean:
      return size == 0 && payload <= 1;
    case Formats::Json::Compiled::Kind::Integer:
      return size == 0;
    case Formats::Json::Compiled::Kind::Real:
      return size == 0 && __builtin_isfinite(Data::bit_cast<R64>(payload));
    case Formats::Json::Compiled::Kind::String:
      return consume(offset, payload, size);
    case Formats::Json::Compiled::Kind::Array:
      return validate_table(offset, payload, size, depth, False);
    case Formats::Json::Compiled::Kind::Object:
      return validate_table(offset, payload, size, depth, True);
    }

    return False;
  }

  auto validate_table(Count offset, U64 distance, Count size, Count depth, Bool object) -> Bool {
    const Count stride = object ? member_size : node_size;
    Count entry = cursor;
    if (depth == Formats::Json::Node::nesting_limit) {
      return False;
    }

    if (!consume(offset, distance, size * stride)) {
      return False;
    }

    // Every referenced range begins at the current cursor. A second reference to the same nonempty
    // range would point behind the cursor and fail, even if its bytes form valid nodes.
    for (Count i = 0; i < size; i++, entry += stride) {
      if (!validate_value(entry + stride - node_size, depth + 1)) {
        return False;
      }

      if (object) {
        const U8* name = bytes.get_data() + entry;
        const U32 tag = Data::read<Data::ByteOrder::Little, U32>(name + 12);
        const U64 name_distance = Data::read<Data::ByteOrder::Little, U64>(name);
        const U32 length = Data::read<Data::ByteOrder::Little, U32>(name + 8);
        if (tag != U32(Formats::Json::Compiled::Kind::String)) {
          return False;
        }

        if (!consume(entry, name_distance, length)) {
          return False;
        }
      }
    }

    return True;
  }

  View::Bytes bytes;
  Count cursor = header_size;
};

auto Formats::Json::Compiled::compile(
    View::Bytes source,
    Container::Resizable<Access::Bytes> output) -> Storage::Option<View::Bytes> {
  Allocator::Arena arena;
  const auto pack = [&](const Node& root) -> Storage::Option<View::Bytes> {
    JsonPacker measured;
    if (!measured.pack(root)) {
      return {};
    }

    const Count size = measured.get_size();
    const auto write = [&](Access::Bytes bytes) -> Storage::Option<View::Bytes> {
      if (bytes.get_size() != size) {
        return {};
      }

      JsonPacker packer(bytes.get_data());
      if (!packer.pack(root)) {
        return {};
      }

      return bytes.get_view();
    };

    const auto unavailable = [] { return Storage::Option<View::Bytes>(); };

    return output.forgetful_resize(size).visit(write, unavailable);
  };

  const auto invalid = [] { return Storage::Option<View::Bytes>(); };

  return Node::parse(arena, source).visit(pack, invalid);
}

auto Formats::Json::Compiled::open(View::Bytes bytes) -> Storage::Option<Compiled> {
  if (!JsonLayout(bytes).validate()) {
    return {};
  }

  return Compiled(bytes.get_data() + root_offset);
}

auto Formats::Json::Compiled::get_kind() const -> Kind {
  return Kind(Data::read<Data::ByteOrder::Little, U32>(record + 12));
}

auto Formats::Json::Compiled::get_size() const -> Count {
  return Data::read<Data::ByteOrder::Little, U32>(record + 8);
}

auto Formats::Json::Compiled::get_boolean() const -> Bool {
  return get_kind() == Kind::Boolean && record[0] != 0;
}

auto Formats::Json::Compiled::get_integer() const -> S64 {
  return get_kind() == Kind::Integer ? Data::read<Data::ByteOrder::Little, S64>(record) : S64(0);
}

auto Formats::Json::Compiled::get_real() const -> R64 {
  if (get_kind() != Kind::Real) {
    return 0.0;
  }

  const U64 bits = Data::read<Data::ByteOrder::Little, U64>(record);
  return Data::bit_cast<R64>(bits);
}

static auto get_payload(const U8* record) -> const U8* {
  return record + Data::read<Data::ByteOrder::Little, U64>(record);
}

auto Formats::Json::Compiled::get_string() const -> View::Bytes {
  if (get_kind() != Kind::String) {
    return View::Bytes();
  }

  const Count size = get_size();
  if (size == 0) {
    return View::Bytes();
  }

  return View::Bytes(*get_payload(record), size);
}

auto Formats::Json::Compiled::get_element(Count index) const -> Storage::Option<Compiled> {
  if (get_kind() != Kind::Array || index >= get_size()) {
    return {};
  }

  return Compiled(get_payload(record) + index * node_size);
}

auto Formats::Json::Compiled::get_member(Count index) const -> Storage::Option<Compiled> {
  if (get_kind() != Kind::Object || index >= get_size()) {
    return {};
  }

  return Compiled(get_payload(record) + index * member_size + node_size);
}

auto Formats::Json::Compiled::get_member(View::Bytes name) const -> Storage::Option<Compiled> {
  if (get_kind() != Kind::Object) {
    return {};
  }

  const U8* member = get_payload(record);
  const Count size = get_size();
  for (Count i = 0; i < size; i++, member += member_size) {
    if (Compiled(member).get_string() == name) {
      return Compiled(member + node_size);
    }
  }

  return {};
}

auto Formats::Json::Compiled::get_name(Count index) const -> Storage::Option<View::Bytes> {
  if (get_kind() != Kind::Object || index >= get_size()) {
    return {};
  }

  return Compiled(get_payload(record) + index * member_size).get_string();
}

class JsonText {
 public:
  JsonText(U8* data = nullptr) : data(data) {}

  auto get_size() const -> Count { return size; }

  auto is_valid() const -> Bool { return valid; }

  auto operator<<(View::Bytes text) -> JsonText& {
    const Count length = text.get_size();
    if (length > maximum_size - size) {
      valid = False;
      return *this;
    }

    if (data) {
      Data::copy(data + size, text.get_data(), length);
    }

    size += length;
    return *this;
  }

  template <typename scalar_type>
  auto operator<<(scalar_type value) -> JsonText& {
    Storage::Bytes<32> digits;
    Writer::Textual writer(digits.get_access());
    writer << value;
    if (!writer.is_valid()) {
      valid = False;
      return *this;
    }

    return operator<<(View::Bytes(writer));
  }

 private:
  U8* data;
  Count size = 0;
  Bool valid = True;
};

static auto write_value(JsonText& text, Formats::Json::Compiled value) -> Bool;

static auto write_table(JsonText& text, Formats::Json::Compiled value, Bool object) -> Bool {
  text << (object ? "{"_view : "["_view);

  const Count size = value.get_size();
  const auto fail = [] { return False; };

  for (Count i = 0; i < size; i++) {
    if (i != 0) {
      text << ","_view;
    }

    if (object) {
      const auto write_name = [&](View::Bytes name) {
        Formats::Json::Text::write_string(text, name);
      };

      const auto missing = [] {};

      value.get_name(i).visit(write_name, missing);
      text << ":"_view;
    }

    const auto write_child = [&](Formats::Json::Compiled child) {
      return write_value(text, child);
    };

    const auto child = object ? value.get_member(i) : value.get_element(i);
    if (!child.visit(write_child, fail)) {
      return False;
    }
  }

  text << (object ? "}"_view : "]"_view);
  return text.is_valid();
}

static auto write_value(JsonText& text, Formats::Json::Compiled value) -> Bool {
  switch (value.get_kind()) {
  case Formats::Json::Compiled::Kind::Null:
    text << "null"_view;
    break;
  case Formats::Json::Compiled::Kind::Boolean:
    text << value.get_boolean();
    break;
  case Formats::Json::Compiled::Kind::Integer:
    text << value.get_integer();
    break;
  case Formats::Json::Compiled::Kind::Real:
    text << value.get_real();
    break;
  case Formats::Json::Compiled::Kind::String:
    Formats::Json::Text::write_string(text, value.get_string());
    break;
  case Formats::Json::Compiled::Kind::Array:
    return write_table(text, value, False);
  case Formats::Json::Compiled::Kind::Object:
    return write_table(text, value, True);
  }

  return text.is_valid();
}

auto Formats::Json::Compiled::format(Container::Resizable<Access::Bytes> output) const
    -> Storage::Option<View::Bytes> {
  JsonText measured;
  if (!write_value(measured, *this)) {
    return {};
  }

  const Count size = measured.get_size();
  const auto write = [&](Access::Bytes destination) -> Storage::Option<View::Bytes> {
    if (destination.get_size() != size) {
      return {};
    }

    JsonText text(destination.get_data());
    if (!write_value(text, *this)) {
      return {};
    }

    return destination.get_view();
  };

  const auto unavailable = [] { return Storage::Option<View::Bytes>(); };

  return output.forgetful_resize(size).visit(write, unavailable);
}
