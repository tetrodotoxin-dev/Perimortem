// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/access/bytes.hpp"
#include "perimortem/core/storage/option.hpp"
#include "perimortem/core/view/bytes.hpp"

namespace Perimortem::Serialization::Formats {
// Version uses the `major.minor.patch` release form and numeric order of SemVer 2.0.0. Each
// component ranges from 0 to 65,535, with prerelease labels and build metadata excluded.
class Version {
 public:
  constexpr Version() = default;

  constexpr Version(U16 major, U16 minor, U16 patch) : components(major, minor, patch) {}

  constexpr auto get_major() const -> U16 { return components[0]; }

  constexpr auto get_minor() const -> U16 { return components[1]; }

  constexpr auto get_patch() const -> U16 { return components[2]; }

  static constexpr auto get_max_serialized_size() -> Count { return 17; }

  // Parses a complete version in decimal. The version `0.0.0` is valid.
  static constexpr auto parse(Core::View::Bytes text) -> Core::Storage::Option<Version> {
    const Count size = text.get_size();
    constexpr Count maximum_size = get_max_serialized_size();
    if (size < 5 || size > maximum_size) {
      return {};
    }

    Version parsed;
    Count cursor = 0;
    for (Count index = 0; index < 3; ++index) {
      const Count begin = cursor;
      U32 value = 0;
      for (; cursor < size; ++cursor) {
        const U8 byte = text[cursor];
        if (byte < '0' || byte > '9') {
          break;
        }

        if (cursor != begin && value == 0) {
          return {};
        }

        value = value * 10 + U32(byte - '0');
        if (value > 65'535) {
          return {};
        }
      }

      if (cursor == begin) {
        return {};
      }

      parsed.components[index] = U16(value);
      if (index != 2) {
        if (text[cursor] != '.') {
          return {};
        }

        ++cursor;
      }
    }

    if (cursor != size) {
      return {};
    }

    return parsed;
  }

  constexpr auto operator==(const Version& rhs) const -> Bool {
    return components[0] == rhs.components[0] && components[1] == rhs.components[1] &&
           components[2] == rhs.components[2];
  }

  constexpr auto operator!=(const Version& rhs) const -> Bool { return !(*this == rhs); }

  constexpr auto operator<(const Version& rhs) const -> Bool {
    for (Count index = 0; index < 3; ++index) {
      if (components[index] != rhs.components[index]) {
        return components[index] < rhs.components[index];
      }
    }

    return False;
  }

  constexpr auto operator>(const Version& rhs) const -> Bool { return rhs < *this; }

  // Writes all three components without a null terminator. Insufficient space leaves output intact.
  constexpr auto serialize(Core::Access::Bytes output) const
      -> Core::Storage::Option<Core::View::Bytes> {
    Count required_size = 2;
    for (const U16 component : components) {
      required_size += decimal_size(component);
    }

    if (output.get_size() < required_size) {
      return {};
    }

    U8* data = output.get_data();
    Count cursor = required_size;
    for (Count index = 3; index > 0; --index) {
      U16 value = components[index - 1];
      do {
        data[--cursor] = U8('0' + value % 10);
        value /= 10;
      } while (value != 0);

      if (index > 1) {
        data[--cursor] = '.';
      }
    }

    return Core::View::Bytes(data[0], required_size);
  }

 private:
  static constexpr auto decimal_size(U16 value) -> Count {
    Count size = 1;
    while (value >= 10) {
      value /= 10;
      ++size;
    }

    return size;
  }

  U16 components[3] = {};
};

}  // namespace Perimortem::Serialization::Formats
