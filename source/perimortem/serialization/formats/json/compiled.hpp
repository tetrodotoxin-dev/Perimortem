// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/access/bytes.hpp"
#include "perimortem/memory/container/resizable.hpp"

namespace Perimortem::Serialization::Formats::Json {
// Compiled reads one node directly from packed JSON. Each string or child table is located by an
// offset from the record that names it. Keep the buffer unchanged while using its nodes or string
// Views. After moving the buffer, open it again at its new address. Typed getters return zero or an
// empty View for another kind. A missing child returns None, allowing callers to distinguish it
// from a present node with kind Null.
class Compiled {
 public:
  enum class Kind : U8 {
    Null = 0,
    Boolean = 1,
    Integer = 2,
    Real = 3,
    String = 4,
    Array = 5,
    Object = 6,
  };

  // Compiles the textual Node dialect into the supplied buffer. One resize replaces the output
  // after parsing and sizing. Use separate storage for source and output. The temporary Arena holds
  // the parsed tree only until compilation returns.
  static EXPORTED(PERIMORTEM) auto compile(
      Core::View::Bytes source,
      Memory::Container::Resizable<Core::Access::Bytes> output)
      -> Core::Storage::Option<Core::View::Bytes>;

  // Validates the version and entire compiled tree, then returns the root without allocating. The
  // bytes can be embedded or copied and opened directly, regardless of alignment.
  static EXPORTED(PERIMORTEM) auto open(Core::View::Bytes bytes) -> Core::Storage::Option<Compiled>;

  // Formats this node as JSON text in separate storage. A Real outside the writer's range fails
  // before changing the destination.
  EXPORTED(PERIMORTEM) auto format(Memory::Container::Resizable<Core::Access::Bytes> output) const
      -> Core::Storage::Option<Core::View::Bytes>;

  EXPORTED(PERIMORTEM) auto get_kind() const -> Kind;
  EXPORTED(PERIMORTEM) auto get_size() const -> Count;
  EXPORTED(PERIMORTEM) auto get_boolean() const -> Bool;
  EXPORTED(PERIMORTEM) auto get_integer() const -> S64;
  EXPORTED(PERIMORTEM) auto get_real() const -> R64;
  EXPORTED(PERIMORTEM) auto get_string() const -> Core::View::Bytes;
  EXPORTED(PERIMORTEM) auto get_element(Count index) const -> Core::Storage::Option<Compiled>;

  // Object members retain their source order. A name lookup returns the first match.
  EXPORTED(PERIMORTEM) auto get_member(Count index) const -> Core::Storage::Option<Compiled>;
  EXPORTED(PERIMORTEM) auto get_member(Core::View::Bytes name) const
      -> Core::Storage::Option<Compiled>;
  EXPORTED(PERIMORTEM) auto get_name(Count index) const -> Core::Storage::Option<Core::View::Bytes>;

 protected:
  // The record and all its links must already have passed open's validation.
  Compiled(const U8* record) : record(record) {}

  const U8* record;
};

static_assert(sizeof(Compiled) == sizeof(const U8*));

}  // namespace Perimortem::Serialization::Formats::Json
