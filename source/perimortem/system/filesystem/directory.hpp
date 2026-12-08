// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/data.hpp"
#include "perimortem/memory/container/vector.hpp"
#include "perimortem/system/filesystem/entry.hpp"
#include "perimortem/system/filesystem/path.hpp"

namespace Perimortem::System::Filesystem {

// Directory creates host directories and enumerates their immediate children.
// Callers retain their paths and choose whether to visit Views or list owning
// copies.
//
// Each operation queries the current location. An earlier observation cannot
// establish that the same directory still occupies it, so Directory retains
// neither a Path nor a host handle between operations.
class Directory {
 private:
  class Callback {
   public:
    virtual auto invoke(View::Path path, const Entry& entry) -> Bool = 0;

   protected:
    ~Callback() = default;
  };

 public:
  Directory() = delete;

  // Creates the directory selected by path. Parent directories must exist,
  // and an existing entry is left unchanged.
  static EXPORTED(PERIMORTEM) auto create(View::Path path) -> Bool;

  // Creates the directory or accepts an existing direct directory. An existing
  // link, file or other entry fails. Parent links retain host behavior.
  static EXPORTED(PERIMORTEM) auto open_or_create(View::Path path) -> Bool;

  // Enumerates immediate children in host order, supplying each Path and Entry
  // observation and skipping dot and parent entries. Returning False from the
  // callback stops the scan successfully. Directory failures are logged and
  // return False, including failures after earlier callbacks have run.
  // To retain a child, construct an owning Path from its View. Entry can be
  // copied directly. The supplied View is valid only during its callback.
  //
  // Enumeration follows the supplied Path, including directory links. Children
  // are classified without following their final links. Entries that disappear
  // before inspection are skipped. A callback may receive an observation of an
  // entry that has since changed or disappeared. Additions and removals during
  // callbacks need not be reflected in the remaining scan.
  // Names outside Path's supported format fail the scan with a diagnostic.
  template <typename callback_type>
  static auto enumerate(View::Path path, callback_type callback) -> Bool {
    struct Adapter final : Callback {
      callback_type& function;

      Adapter(callback_type& function) : function(function) {}

      auto invoke(View::Path path, const Entry& entry) -> Bool override {
        return function(path, entry);
      }
    };

    // The adapter keeps capturing callbacks typed while the compiled loop
    // owns platform headers. It adds one virtual call per child without an
    // allocator or an untyped callback context.
    Adapter adapter(callback);
    return enumerate_entries(path, adapter);
  }

  // Appends independent child Paths to output in enumeration order. A failed
  // scan removes its additions while preserving earlier values. Growth can
  // retain extra capacity and invalidate references even when the scan fails.
  // Allocation arguments select each Path's storage, such as its Arena.
  // Values placed in an Arena container must also use Arena backed Path storage
  // so resetting the container releases their bytes together.
  // Rollback removes values but does not reclaim bytes from an Arena.
  // Collection uses enumerate's observation rules and creates no snapshot.
  template <
      typename bytes_type,
      typename allocator_type,
      typename... allocation_type>
  static auto list(
      View::Path path,
      Memory::Container::Vector<Path<bytes_type>, allocator_type>& output,
      allocation_type&... allocation) -> Bool {
    const Count previous_size = output.get_size();
    const auto collect = [&](View::Path child, const Entry&) -> Bool {
      Path<bytes_type> selected(child, allocation...);
      output.insert(Core::Data::take(selected));
      return True;
    };

    const Bool complete = enumerate(path, collect);
    if (!complete) {
      output.retain(0, previous_size);
    }

    return complete;
  }

 private:
  static EXPORTED(PERIMORTEM) auto enumerate_entries(
      View::Path path,
      Callback& callback) -> Bool;
};

}  // namespace Perimortem::System::Filesystem
