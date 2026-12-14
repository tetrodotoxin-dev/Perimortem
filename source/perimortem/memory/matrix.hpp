// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/access/matrix.hpp"
#include "perimortem/core/diagnostics/log.hpp"
#include "perimortem/core/math/domain.hpp"
#include "perimortem/core/storage/option.hpp"
#include "perimortem/core/storage/result.hpp"
#include "perimortem/core/view/matrix.hpp"
#include "perimortem/core/view/null_terminated.hpp"
#include "perimortem/memory/thread/vector.hpp"

namespace Perimortem::Memory {
// Matrix stores a two dimensional Domain in one contiguous row major allocation. Adjacent columns
// occupy adjacent values without a separate allocation for each row. A flat index cannot
// distinguish a column past the right edge from the next row. Domain therefore resolves the column
// and row independently before Matrix calculates that index, keeping each boundary rule on its
// declared axis.
//
// A Matrix has one live value per coordinate. Its area must fit in the allocator's storage limit.
// An empty axis leaves no addressable values. `get_view()` and `get_access()` expose the shape
// together with its row major storage but do not carry the Domain's boundary policies. They remain
// valid until Matrix storage changes. Matrix indexing retains those policies.
//
// Its Boundary arguments follow Domain directly. No arguments select Clip, one selects the same
// rule for both axes, and two select column then row behavior.
template <typename type, Core::Math::Boundary... boundaries>
class Matrix {
 public:
  enum class Failure : U8 {
    BadDimensions,
  };

  constexpr Matrix() = default;
  constexpr Matrix(const Matrix&) = default;
  constexpr Matrix(Matrix&& source) {
    Core::Data::swap(values, source.values);
    Core::Data::swap(domain, source.domain);
  }

  constexpr auto operator=(const Matrix&) -> Matrix& = default;
  constexpr auto operator=(Matrix&& source) -> Matrix& {
    if (this != &source) {
      Core::Data::swap(values, source.values);
      Core::Data::swap(domain, source.domain);
    }

    return *this;
  }

  // Creation copies from the source View. Values beyond the Domain's extent are ignored, and
  // missing positions receive the type's default value. The resulting Matrix has one value for
  // every coordinate.
  static auto create(
      Core::Math::Domain<2, boundaries...> source_domain,
      Core::View::Vector<type> source) -> Matrix
    requires(__is_constructible(type, const type&) && __is_constructible(type))
  {
    const U64 area = get_area(source_domain);
    if (area > Count::max) [[unlikely]] {
      Core::Diagnostics::Log::fatal("Matrix area exceeds the range of Count."_view);
    }

    const Count count = area;
    Thread::Vector<type> copied(count);
    for (Count index = 0; index < count && index < source.get_size(); index++) {
      copied.insert(source.get_data()[index]);
    }

    if (copied.get_size() < count) {
      const type padding = type();
      while (copied.get_size() < count) {
        copied.insert(padding);
      }
    }

    Matrix matrix;
    Core::Data::swap(matrix.values, copied);
    matrix.domain = source_domain;
    return matrix;
  }

  // Projection consumes a flat Thread Vector by moving its allocation without copying values. Its
  // length must equal the Domain's area, so every coordinate has one existing value. A mismatch
  // leaves the supplied vector with its values.
  static auto project(
      Core::Math::Domain<2, boundaries...> source_domain,
      Thread::Vector<type>&& source) -> Core::Storage::Result<Matrix, Failure> {
    const U64 area = get_area(source_domain);
    if (source.get_size() != area) {
      return Failure::BadDimensions;
    }

    Matrix matrix;
    Core::Data::swap(matrix.values, source);
    matrix.domain = source_domain;
    return matrix;
  }

  constexpr auto get_domain() const -> Core::Math::Domain<2, boundaries...> { return domain; }

  constexpr auto get_column_count() const -> U32 { return domain.get_extent(0); }

  constexpr auto get_row_count() const -> U32 { return domain.get_extent(1); }

  constexpr operator Core::View::Matrix<type, 2>() const { return get_view(); }

  constexpr auto get_view() const -> Core::View::Matrix<type, 2> {
    return Core::View::Matrix<type, 2>(domain.get_size(), values.get_view());
  }

  // Provides writable access to the current shape without changing storage. Empty storage supplies
  // an empty Access with the same geometry.
  constexpr auto get_access() -> Core::Access::Matrix<type, 2> {
    return Core::Access::Matrix<type, 2>(domain.get_size(), values.get_access());
  }

  constexpr auto is_empty() const -> Bool { return domain.is_empty(); }

  // Clip can reject a coordinate, and no policy can select a value from an empty axis. A successful
  // lookup returns a reference that remains valid until Matrix storage changes.
  constexpr auto operator[](Core::Math::Point<S64, 2> point) const
      -> Core::Storage::Option<const type&> {
    const auto select_value =
        [this](Core::Math::Point<U32, 2> mapped) -> Core::Storage::Option<const type&> {
      return values[get_index(mapped)];
    };

    const auto outside = []() -> Core::Storage::Option<const type&> { return {}; };

    return domain.resolve(point).visit(select_value, outside);
  }

  constexpr auto operator[](Core::Math::Point<S64, 2> point) -> Core::Storage::Option<type&> {
    const auto select_value =
        [this](Core::Math::Point<U32, 2> mapped) -> Core::Storage::Option<type&> {
      return values[get_index(mapped)];
    };

    const auto outside = []() -> Core::Storage::Option<type&> { return {}; };

    return domain.resolve(point).visit(select_value, outside);
  }

 private:
  static constexpr auto get_area(const Core::Math::Domain<2, boundaries...>& source_domain) -> U64 {
    return U64(source_domain.get_extent(0)) * source_domain.get_extent(1);
  }

  constexpr auto get_index(Core::Math::Point<U32, 2> point) const -> Count {
    Count index = point[1];
    index *= get_column_count();
    index += point[0];
    return index;
  }

  Thread::Vector<type> values;
  Core::Math::Domain<2, boundaries...> domain;
};

}  // namespace Perimortem::Memory
