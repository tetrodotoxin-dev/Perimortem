// # Tetrodotoxin
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/data.hpp"
#include "perimortem/memory/allocator/array.hpp"
#include "perimortem/memory/container/vector.hpp"

namespace Perimortem::Memory::Compile {

// `Compile::Vector` provides temporary values only during constant evaluation.
// Every capacity slot has a live value, so insertion and relocation assign
// existing objects rather than beginning individual lifetimes in raw storage.
// Immediate allocation prevents this allocator from becoming a runtime path to
// new. Writable access observes existing capacity without allocating. A default
// Vector supplies empty writable Access until values are inserted.
template <typename type>
class Vector final : public Container::Vector<type, Allocator::Array> {

 public:
  consteval Vector() = default;

  consteval Vector(const Vector& rhs) {
    Container::Vector<type, Allocator::Array>::copy_from(rhs);
  }

  consteval Vector(Vector&& rhs) {
    Container::Vector<type, Allocator::Array>::take(Core::Data::take(rhs));
  }

  constexpr ~Vector() = default;

  consteval auto insert(type value) -> type& {
    return Container::Vector<type, Allocator::Array>::insert(
        Core::Data::take(value));
  }

  consteval auto operator=(const Vector& rhs) -> Vector& {
    if (this != &rhs) {
      Container::Vector<type, Allocator::Array>::clear();
      Container::Vector<type, Allocator::Array>::copy_from(rhs);
    }

    return *this;
  }

  consteval auto operator=(Vector&& rhs) -> Vector& {
    if (this != &rhs) {
      Container::Vector<type, Allocator::Array>::reset();
      Container::Vector<type, Allocator::Array>::take(Core::Data::take(rhs));
    }

    return *this;
  }
};

}  // namespace Perimortem::Memory::Compile
