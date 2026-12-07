// # Tetrodotoxin
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/data.hpp"
#include "perimortem/core/storage/option.hpp"
#include "perimortem/memory/container/vector.hpp"
#include "perimortem/system/filesystem/entry.hpp"
#include "perimortem/system/filesystem/path.hpp"

namespace Perimortem::System::Filesystem {

// Directory retains an owning Path observed as a host directory. Copies own
// independent Path storage. Opening retains no directory handle, so a later
// operation observes whatever occupies that location at that time. Links keep
// host behavior and provide no confinement.
class Directory {
 private:
  class Callback {
   public:
    virtual auto invoke(const Path& path, const Entry& entry) -> Bool = 0;

   protected:
    ~Callback() = default;
  };

 public:
  Directory(const Directory&) = default;
  auto operator=(const Directory&) -> Directory& = default;
  Directory(Directory&& source) = default;
  auto operator=(Directory&& source) -> Directory& = default;
  ~Directory() = default;

  // Some retains an independent Path copy when the host reports a directory.
  // None reports a missing location, another object type or observation
  // failure.
  static EXPORTED(PERIMORTEM) auto open(const Path& path)
      -> Core::Storage::Option<Directory>;

  // Creates exactly this directory. Existing entries and missing parents
  // fail. Some retains an independent Path for the newly created directory.
  // None reports host failure and creates no parents.
  static EXPORTED(PERIMORTEM) auto create(const Path& path)
      -> Core::Storage::Option<Directory>;

  // Returns a newly created or existing direct directory. An existing link,
  // file or other entry fails. Parent links retain host behavior. This observes
  // the final entry and supplies no confinement or later stability guarantee.
  static EXPORTED(PERIMORTEM) auto open_or_create(const Path& path)
      -> Core::Storage::Option<Directory>;

  // Enumerates immediate children in host order, supplying each Path and Entry
  // observation and skipping dot and parent entries. Returning False from the
  // callback stops the scan successfully. Directory failures are logged and
  // return False, including failures after earlier callbacks have run.
  // Copy a supplied Path or Entry if it must outlive its callback.
  //
  // Enumeration follows this Directory's current host location. Child entries
  // are classified without following links. Entries that disappear before
  // inspection are skipped. A callback may still receive an observation of an
  // entry that has since changed or disappeared. Additions and removals during
  // callbacks need not be reflected in the remaining scan.
  // Names outside Path's supported format fail the scan with a diagnostic.
  template <typename callback_type>
  auto enumerate(callback_type callback) const -> Bool {
    struct Adapter final : Callback {
      callback_type& function;

      Adapter(callback_type& function) : function(function) {}

      auto invoke(const Path& path, const Entry& entry) -> Bool override {
        return function(path, entry);
      }
    };

    Adapter adapter(callback);
    return enumerate_entries(adapter);
  }

  // Appends independent child Paths to output in enumeration order. A failed
  // scan removes its additions while preserving earlier values. Growth can
  // retain extra capacity and invalidate references even when the scan fails.
  // Each Path owns heap storage, so output's allocator must run destructors.
  // Collection uses enumerate's observation rules and creates no snapshot.
  template <typename allocator_type>
  auto list(Memory::Container::Vector<Path, allocator_type>& output) const
      -> Bool {
    const Count previous_size = output.get_size();
    const auto collect = [&](const Path& child, const Entry&) -> Bool {
      output.insert(child);
      return True;
    };

    const Bool complete = enumerate(collect);
    if (!complete) {
      output.retain(0, previous_size);
    }

    return complete;
  }

  auto get_path() const -> const Path& { return path; }

  // Opens the captured [work] anchor. Later process working directory changes
  // do not retarget the returned Directory.
  static EXPORTED(PERIMORTEM) auto current()
      -> Core::Storage::Option<Directory>;

 private:
  EXPORTED(PERIMORTEM) auto enumerate_entries(Callback& callback) const -> Bool;

  Directory(const Path& path) : path(path) {}

  Path path;
};

}  // namespace Perimortem::System::Filesystem
