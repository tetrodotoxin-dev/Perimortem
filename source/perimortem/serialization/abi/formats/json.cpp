// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/serialization/abi/formats/json.h"

#include "perimortem/serialization/formats/json/compiled.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::Memory;
using namespace Perimortem::Serialization;

class JsonAbiValue : public Formats::Json::Compiled {
 public:
  JsonAbiValue(perimortem_json_value value) : Compiled(Data::cast<const U8>(value)) {}

  JsonAbiValue(Formats::Json::Compiled value) : Compiled(value) {}

  auto get_abi() const -> perimortem_json_value {
    return Data::cast<const perimortem_json_record>(record);
  }
};

static auto empty_value() -> perimortem_json_value {
  return {};
}

static auto empty_view() -> perimortem_option_view_bytes {
  return {};
}

static auto as_abi(Formats::Json::Compiled value) -> perimortem_json_value {
  return JsonAbiValue(value).get_abi();
}

static auto as_optional_bytes(View::Bytes bytes) -> perimortem_option_view_bytes {
  return perimortem_option_view_bytes(bytes.get_data(), bytes.get_size());
}

static auto read_range(perimortem_view_bytes bytes) -> Storage::Option<View::Bytes> {
  if (bytes.size == 0) {
    return View::Bytes();
  }

  if (!bytes.data || bytes.size > Count::max) {
    return {};
  }

  return View::Bytes(bytes.data[0], bytes.size);
}

static auto clear(void* context) -> void {
  const auto& output = *Data::cast<perimortem_resizable_bytes>(context);
  output.clear(output.context);
}

static auto get_size(const void* context) -> Count {
  const auto& output = *Data::cast<perimortem_resizable_bytes>(context);
  return output.get_size(output.context);
}

static auto as_access(perimortem_option_access_bytes storage, Count size)
    -> Storage::Option<Access::Bytes> {
  if (!storage.data || storage.size != size) {
    return {};
  }

  return Access::Bytes(storage.data[0], size);
}

static auto resize(void* context, Count size) -> Storage::Option<Access::Bytes> {
  const auto& output = *Data::cast<perimortem_resizable_bytes>(context);
  return as_access(output.resize(output.context, size), size);
}

static auto forgetful_resize(void* context, Count size) -> Storage::Option<Access::Bytes> {
  const auto& output = *Data::cast<perimortem_resizable_bytes>(context);
  return as_access(output.forgetful_resize(output.context, size), size);
}

auto perimortem_json_compile(perimortem_view_bytes source, perimortem_resizable_bytes output)
    -> perimortem_option_view_bytes {
  if (!output.resize || !output.forgetful_resize || !output.get_size || !output.clear) {
    return {};
  }

  const Container::Resizable<Access::Bytes> buffer(
      &output, resize, forgetful_resize, get_size, clear);
  const auto compile = [&](View::Bytes bytes) {
    return Formats::Json::Compiled::compile(bytes, buffer).visit(as_optional_bytes, empty_view);
  };

  return read_range(source).visit(compile, empty_view);
}

auto perimortem_json_open(perimortem_view_bytes source) -> perimortem_json_value {
  const auto open = [&](View::Bytes bytes) {
    return Formats::Json::Compiled::open(bytes).visit(as_abi, empty_value);
  };

  return read_range(source).visit(open, empty_value);
}

auto perimortem_json_format(perimortem_json_value root, perimortem_resizable_bytes output)
    -> perimortem_option_view_bytes {
  if (!output.resize || !output.forgetful_resize || !output.get_size || !output.clear) {
    return {};
  }

  if (!root) {
    return {};
  }

  const Container::Resizable<Access::Bytes> buffer(
      &output, resize, forgetful_resize, get_size, clear);
  return JsonAbiValue(root).format(buffer).visit(as_optional_bytes, empty_view);
}

auto perimortem_json_get_kind(perimortem_json_value value) -> U8 {
  if (!value) {
    return PERIMORTEM_JSON_MISSING;
  }

  return U8(JsonAbiValue(value).get_kind());
}

auto perimortem_json_get_size(perimortem_json_value value) -> U64 {
  return value ? U64(JsonAbiValue(value).get_size()) : U64(0);
}

auto perimortem_json_get_boolean(perimortem_json_value value) -> U8 {
  return value ? JsonAbiValue(value).get_boolean().value : U8(0);
}

auto perimortem_json_get_integer(perimortem_json_value value) -> S64 {
  return value ? JsonAbiValue(value).get_integer() : S64(0);
}

auto perimortem_json_get_real(perimortem_json_value value) -> R64 {
  return value ? JsonAbiValue(value).get_real() : 0.0;
}

auto perimortem_json_get_string(perimortem_json_value value) -> perimortem_view_bytes {
  const auto text = value ? JsonAbiValue(value).get_string() : View::Bytes();
  return perimortem_view_bytes(text.get_data(), text.get_size());
}

auto perimortem_json_get_element(perimortem_json_value value, U64 index) -> perimortem_json_value {
  if (!value || index > Count::max) {
    return {};
  }

  return JsonAbiValue(value).get_element(index).visit(as_abi, empty_value);
}

auto perimortem_json_get_member(perimortem_json_value value, perimortem_view_bytes name)
    -> perimortem_json_value {
  if (!value) {
    return {};
  }

  const auto find = [&](View::Bytes key) {
    return JsonAbiValue(value).get_member(key).visit(as_abi, empty_value);
  };

  return read_range(name).visit(find, empty_value);
}

auto perimortem_json_get_member_at(perimortem_json_value value, U64 index)
    -> perimortem_json_value {
  if (!value || index > Count::max) {
    return {};
  }

  return JsonAbiValue(value).get_member(index).visit(as_abi, empty_value);
}

auto perimortem_json_get_name(perimortem_json_value value, U64 index)
    -> perimortem_option_view_bytes {
  if (!value || index > Count::max) {
    return {};
  }

  return JsonAbiValue(value).get_name(index).visit(as_optional_bytes, empty_view);
}
