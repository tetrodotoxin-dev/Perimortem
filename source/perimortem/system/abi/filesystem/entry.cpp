// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "perimortem/system/abi/filesystem/entry.h"

#include "perimortem/system/filesystem/entry.hpp"

using namespace Perimortem::Core;
using namespace Perimortem::System;

static_assert(U8(Filesystem::Entry::Kind::Unknown) == PERIMORTEM_FILESYSTEM_ENTRY_UNKNOWN);
static_assert(U8(Filesystem::Entry::Kind::File) == PERIMORTEM_FILESYSTEM_ENTRY_FILE);
static_assert(U8(Filesystem::Entry::Kind::Directory) == PERIMORTEM_FILESYSTEM_ENTRY_DIRECTORY);
static_assert(U8(Filesystem::Entry::Kind::Link) == PERIMORTEM_FILESYSTEM_ENTRY_LINK);
static_assert(U8(Filesystem::Entry::Kind::Other) == PERIMORTEM_FILESYSTEM_ENTRY_OTHER);
static_assert(
    U8(Filesystem::Entry::Failure::Reason::Missing) == PERIMORTEM_FILESYSTEM_ENTRY_MISSING);
static_assert(
    U8(Filesystem::Entry::Failure::Reason::HostError) == PERIMORTEM_FILESYSTEM_ENTRY_HOST_ERROR);
static_assert(
    U8(Filesystem::Entry::Failure::Reason::UnsupportedHost) ==
    PERIMORTEM_FILESYSTEM_ENTRY_UNSUPPORTED_HOST);

class EntryInputPath final : public Filesystem::View::Path {
 public:
  EntryInputPath(perimortem_filesystem_view_path path)
      : Filesystem::View::Path(View::Bytes(path.native.data[0], path.native.size)) {}
};

auto perimortem_filesystem_entry_inspect(perimortem_filesystem_view_path path)
    -> perimortem_filesystem_entry_result {
  if (!path.native.data || path.native.size == 0) {
    return perimortem_filesystem_entry_result{
      .error = perimortem_filesystem_entry_failure(PERIMORTEM_FILESYSTEM_ENTRY_INVALID_ARGUMENT, 0),
      .kind = PERIMORTEM_FILESYSTEM_ENTRY_ERROR};
  }

  const auto observed = [](const Filesystem::Entry& entry) {
    return perimortem_filesystem_entry_result{
      .value = Data::bit_cast<perimortem_filesystem_entry>(entry),
      .kind = PERIMORTEM_FILESYSTEM_ENTRY_VALUE};
  };

  const auto failed = [](Filesystem::Entry::Failure failure) {
    return perimortem_filesystem_entry_result{
      .error = perimortem_filesystem_entry_failure(U8(failure.reason), failure.native_code),
      .kind = PERIMORTEM_FILESYSTEM_ENTRY_ERROR};
  };

  return Filesystem::Entry::inspect(EntryInputPath(path)).visit(observed, failed);
}

auto perimortem_filesystem_entry_rename(
    perimortem_filesystem_view_path source,
    perimortem_filesystem_view_path destination) -> U8 {
  const Bool valid_source = source.native.data && source.native.size != 0;
  const Bool valid_destination = destination.native.data && destination.native.size != 0;
  if (!valid_source || !valid_destination) {
    return 1;
  }

  return Filesystem::Entry::rename(EntryInputPath(source), EntryInputPath(destination)) ? 0 : 1;
}

auto perimortem_filesystem_entry_is_null(perimortem_filesystem_entry entry) -> U8 {
  return Data::bit_cast<Filesystem::Entry>(entry).is_null().value;
}

auto perimortem_filesystem_entry_get_path(perimortem_filesystem_entry entry)
    -> perimortem_filesystem_view_path {
  const auto observed = Data::bit_cast<Filesystem::Entry>(entry);
  if (observed.is_null()) {
    return {};
  }

  const auto native = observed.get_path().get_view();
  return perimortem_filesystem_view_path(
      perimortem_view_bytes(native.get_data(), native.get_size()));
}

auto perimortem_filesystem_entry_get_kind(perimortem_filesystem_entry entry) -> U8 {
  return U8(Data::bit_cast<Filesystem::Entry>(entry).get_kind());
}

auto perimortem_filesystem_entry_get_next(perimortem_filesystem_entry entry)
    -> perimortem_filesystem_entry {
  const auto next = Data::bit_cast<Filesystem::Entry>(entry).get_next();
  return Data::bit_cast<perimortem_filesystem_entry>(next);
}
