// # Tetrodotoxin
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "toolchain/compile/allocation.hpp"

#include "perimortem/core/access/vector.hpp"
#include "perimortem/core/data.hpp"
#include "perimortem/core/view/vector.hpp"

namespace Perimortem::Memory::Compile {

// Object gives constant evaluated containers one separately allocated value
// whose address survives container growth. Every constructor is consteval, so
// neither the allocation nor a pointer into it can escape into runtime code.
//
// Default construction has no allocation. Copying a populated Object creates
// independent storage. Moving transfers the exact allocation so existing
// pointers retain their target and leaves the source empty and reusable.
template <typename type>
class Object {
 public:
  consteval Object() = default;
  constexpr ~Object() = default;

  consteval Object(const type& value) : allocation(1) {
    *allocation.get_data() = value;
  }

  consteval Object(const Object& rhs) {
    if (rhs.allocation.get_data()) {
      allocation = Toolchain::Compile::Allocation<type>(1);
      *allocation.get_data() = *rhs.allocation.get_data();
    }
  }

  consteval Object(Object&& rhs)
      : allocation(Core::Data::take(rhs.allocation)) {}

  consteval auto operator=(const Object& rhs) -> Object& {
    if (this == &rhs) {
      return *this;
    }

    if (!rhs.allocation.get_data()) {
      allocation = Toolchain::Compile::Allocation<type>();
      return *this;
    }

    if (!allocation.get_data()) {
      allocation = Toolchain::Compile::Allocation<type>(1);
    }

    *allocation.get_data() = *rhs.allocation.get_data();
    return *this;
  }

  consteval auto operator=(Object&& rhs) -> Object& {
    allocation = Core::Data::take(rhs.allocation);
    return *this;
  }

  constexpr auto get_view() const -> Core::View::Vector<type> {
    if (!allocation.get_data()) {
      return {};
    }

    return Core::View::Vector<type>(allocation.get_data()[0], 1);
  }

  constexpr auto get_access() -> Core::Access::Vector<type> {
    return Core::Access::Vector<type>(
        allocation.get_data(), allocation.get_capacity());
  }

 private:
  Toolchain::Compile::Allocation<type> allocation;
};

}  // namespace Perimortem::Memory::Compile
