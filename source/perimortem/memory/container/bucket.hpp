// # Tetrodotoxin
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/data.hpp"

namespace Perimortem::Memory::Container {

// Bucket keeps a Map key and value together during construction and rehashing.
// Allocator aware construction copies nested storage when necessary so both
// members remain valid under the destination allocator's lifetime.
template <typename key_type, typename value_type>
struct Bucket {
  Bucket(const key_type& key, const value_type& value)
      : key(key), value(value) {}
  Bucket(const key_type& key, value_type&& value)
      : key(key), value(Core::Data::take(value)) {}

  template <typename allocator_type>
  Bucket(allocator_type& allocator, Bucket&& source)
    requires(allocator_type::template needs_materialization<key_type>() ||
             allocator_type::template needs_materialization<value_type>())
      : key(allocator.materialize(source.key)),
        value(allocator.materialize(source.value)) {}

  key_type key;
  value_type value;
};

}  // namespace Perimortem::Memory::Container
