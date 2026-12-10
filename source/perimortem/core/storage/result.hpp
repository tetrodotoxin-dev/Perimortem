// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "toolchain/memory/lifetime.hpp"

#include "perimortem/core/data.hpp"

namespace Perimortem::Core::Storage {
// Perimortem's error type that selects exactly one value or error. Results are
// not meant to be stored in anyway and are only to be used as transiant return
// types.
//
// Result stores either alternative directly and destroys the selected object
// when the selection changes or Result is destroyed. Reference values store
// one pointer and leave destruction of the referenced object to the caller.
// Construction copies lvalue candidates and moves from rvalue candidates for
// `value_type` or `error_type`.
//
// Safe visitation is the only way to extract an actual value from Result so
// returning a Result forces all callers to explicitly provide logic for both
// states.
template <typename value_type, typename error_type>
  requires(
      (!__is_lvalue_reference(error_type)) && (!__is_rvalue_reference(error_type)) &&
      (!__is_rvalue_reference(value_type)) &&
      (!__is_same(__remove_cvref(value_type), __remove_cvref(error_type))))
class Result {
 private:
  template <typename selected_type>
  static auto storage_type() -> selected_type;

  template <typename selected_type>
    requires(__is_lvalue_reference(selected_type))
  static auto storage_type() -> __remove_reference_t(selected_type)*;

  static constexpr bool value_requires_destruction =
      !__is_lvalue_reference(value_type) && !__is_trivially_destructible(value_type);
  static constexpr bool error_requires_destruction = !__is_trivially_destructible(error_type);
  static constexpr bool requires_destruction =
      value_requires_destruction || error_requires_destruction;

  template <typename candidate_type>
  static consteval auto value_constructible() -> bool {
    return (!__is_lvalue_reference(value_type) || __is_lvalue_reference(candidate_type)) &&
           __is_constructible(value_type, candidate_type&&);
  }

  template <typename candidate_type>
  static consteval auto error_constructible() -> bool {
    return __is_constructible(error_type, candidate_type&&);
  }

  template <typename candidate_type>
  static consteval auto selects_value() -> bool {
    if constexpr (__is_same(__remove_cvref(candidate_type), __remove_cvref(value_type))) {
      return value_constructible<candidate_type>();
    }

    if constexpr (__is_same(__remove_cvref(candidate_type), __remove_cvref(error_type))) {
      return false;
    }

    return value_constructible<candidate_type>() && !error_constructible<candidate_type>();
  }

  template <typename candidate_type>
  static consteval auto selects_error() -> bool {
    if constexpr (__is_same(__remove_cvref(candidate_type), __remove_cvref(error_type))) {
      return error_constructible<candidate_type>();
    }

    if constexpr (__is_same(__remove_cvref(candidate_type), __remove_cvref(value_type))) {
      return false;
    }

    return error_constructible<candidate_type>() && !value_constructible<candidate_type>();
  }

  template <typename candidate_type>
  static consteval auto accepts() -> bool {
    if constexpr (__is_lvalue_reference(value_type) && selects_value<candidate_type>()) {
      // Binding an lvalue can still create a temporary. Its address would dangle after
      // construction.
      return __is_convertible(candidate_type&, value_type) &&
             !__reference_converts_from_temporary(value_type, candidate_type&);
    }

    return selects_value<candidate_type>() != selects_error<candidate_type>();
  }

  static consteval auto value_copy_constructible() -> bool {
    if constexpr (__is_lvalue_reference(value_type)) {
      return true;
    }

    return __is_constructible(value_type, const value_type&);
  }

  static consteval auto value_move_constructible() -> bool {
    if constexpr (__is_lvalue_reference(value_type)) {
      return true;
    }

    return __is_constructible(value_type, value_type&&);
  }

  static constexpr bool copy_constructible =
      value_copy_constructible() && __is_constructible(error_type, const error_type&);
  static constexpr bool move_constructible =
      value_move_constructible() && __is_constructible(error_type, error_type&&);

  template <typename candidate_type>
  constexpr auto construct_value(candidate_type& candidate) -> void {
    if constexpr (__is_lvalue_reference(value_type)) {
      value_type reference = candidate;
      const auto create = [&reference] { return &reference; };

      Toolchain::Memory::Lifetime::construct<__remove_reference_t(value_type)*>(&value, create);
    } else {
      const auto create = [&candidate] {
        if constexpr (__is_lvalue_reference(candidate_type)) {
          return value_type(candidate);
        } else {
          return value_type(Core::Data::take(candidate));
        }
      };

      Toolchain::Memory::Lifetime::construct<value_type>(&value, create);
    }

    value_selected = True;
  }

  template <typename candidate_type>
  constexpr auto construct_error(candidate_type& candidate) -> void {
    const auto create = [&candidate] {
      if constexpr (__is_lvalue_reference(candidate_type)) {
        return error_type(candidate);
      } else {
        return error_type(Core::Data::take(candidate));
      }
    };

    Toolchain::Memory::Lifetime::construct<error_type>(&error, create);

    value_selected = False;
  }

  constexpr auto get_value() -> decltype(auto) {
    if constexpr (__is_lvalue_reference(value_type)) {
      return *value;
    } else {
      return (value);
    }
  }

  constexpr auto get_value() const -> decltype(auto) {
    if constexpr (__is_lvalue_reference(value_type)) {
      return *value;
    } else {
      return (value);
    }
  }

  constexpr auto get_error() -> error_type& { return error; }

  constexpr auto get_error() const -> const error_type& { return error; }

  constexpr auto destroy_selected() -> void {
    if (value_selected) {
      if constexpr (value_requires_destruction) {
        get_value().~value_type();
      }
    } else {
      if constexpr (error_requires_destruction) {
        error.~error_type();
      }
    }
  }

  constexpr auto construct_copy(const Result& source) -> void {
    if (source.value_selected) {
      if constexpr (__is_lvalue_reference(value_type)) {
        construct_value<value_type>(source.get_value());
      } else {
        construct_value<const value_type&>(source.get_value());
      }
    } else {
      construct_error<const error_type&>(source.get_error());
    }
  }

  constexpr auto construct_move(Result& source) -> void {
    if (source.value_selected) {
      if constexpr (__is_lvalue_reference(value_type)) {
        construct_value<value_type>(source.get_value());
      } else {
        construct_value<value_type>(source.get_value());
      }
    } else {
      construct_error<error_type>(source.get_error());
    }
  }

  union {
    decltype(storage_type<value_type>()) value;
    error_type error;
  };

  Bool value_selected;

 public:
  Result() = delete;

  template <typename candidate_type>
    requires(accepts<candidate_type>())
  constexpr Result(candidate_type&& candidate) {
    if constexpr (selects_value<candidate_type>()) {
      construct_value<candidate_type>(candidate);
    } else {
      construct_error<candidate_type>(candidate);
    }
  }

  constexpr Result(const Result& source)
    requires(copy_constructible)
  {
    construct_copy(source);
  }

  constexpr Result(const Result&)
    requires(!copy_constructible)
  = delete;

  constexpr Result(Result&& source)
    requires(move_constructible)
  {
    construct_move(source);
  }

  constexpr Result(Result&&)
    requires(!move_constructible)
  = delete;

  constexpr ~Result()
    requires(!requires_destruction)
  = default;

  constexpr ~Result()
    requires(requires_destruction)
  {
    destroy_selected();
  }

  constexpr auto operator=(const Result& source) -> Result&
    requires(copy_constructible)
  {
    if (this == &source) {
      return *this;
    }

    destroy_selected();
    construct_copy(source);
    return *this;
  }

  constexpr auto operator=(const Result&) -> Result&
    requires(!copy_constructible)
  = delete;

  constexpr auto operator=(Result&& source) -> Result&
    requires(move_constructible)
  {
    if (this == &source) {
      return *this;
    }

    destroy_selected();
    construct_move(source);
    return *this;
  }

  constexpr auto operator=(Result&&) -> Result&
    requires(!move_constructible)
  = delete;

  template <typename value_callback, typename error_callback>
  constexpr auto visit(value_callback value_visitor, error_callback error_visitor)
      -> decltype(auto) {
    if (value_selected) {
      return value_visitor(get_value());
    }

    return error_visitor(get_error());
  }

  template <typename value_callback, typename error_callback>
  constexpr auto visit(value_callback value_visitor, error_callback error_visitor) const
      -> decltype(auto) {
    if (value_selected) {
      return value_visitor(get_value());
    }

    return error_visitor(get_error());
  }
};

}  // namespace Perimortem::Core::Storage
