// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#include "validation/tests/system/filesystem/file_c.h"

#include "perimortem/system/abi/filesystem/file.h"

typedef struct file_buffer {
  U8 bytes[64];
  Count capacity;
  Count size;
} file_buffer;

static perimortem_access_bytes resize_file_buffer(void* context, Count size) {
  file_buffer* buffer = context;
  if (size > buffer->capacity) {
    return perimortem_access_bytes_create(nullptr, 0);
  }

  buffer->size = size;
  return perimortem_access_bytes_create(buffer->bytes, size);
}

U32 perimortem_validation_file_io(
    perimortem_filesystem_view_path source,
    perimortem_filesystem_view_path destination,
    perimortem_view_bytes contents) {
  if (!perimortem_filesystem_file_append(contents, source)) {
    return 1;
  }

  const perimortem_view_bytes absent = {nullptr, 1};

  if (perimortem_filesystem_file_write(absent, source)) {
    return 2;
  }

  const perimortem_view_bytes empty = {nullptr, 0};

  file_buffer buffer = {.capacity = sizeof(buffer.bytes)};

  const perimortem_resizable_bytes output = {
    .context = &buffer, .resize = resize_file_buffer, .forgetful_resize = resize_file_buffer};

  const perimortem_view_bytes first = perimortem_filesystem_file_read(source, output);
  const U8 equal = perimortem_view_bytes_equal(first, contents);
  if (!equal || first.data != buffer.bytes || buffer.size != contents.size) {
    return 3;
  }

  buffer.capacity = 0;

  const perimortem_view_bytes refused = perimortem_filesystem_file_read(source, output);
  if (refused.data || refused.size != 1 || buffer.size != contents.size) {
    return 4;
  }

  if (!perimortem_filesystem_file_copy(source, destination)) {
    return 5;
  }

  if (!perimortem_filesystem_file_write(empty, source)) {
    return 6;
  }

  const perimortem_view_bytes cleared = perimortem_filesystem_file_read(source, output);
  if (cleared.data || cleared.size != 0 || buffer.size != 0) {
    return 7;
  }

  if (!perimortem_filesystem_file_remove(source)) {
    return 8;
  }

  const perimortem_view_bytes missing = perimortem_filesystem_file_read(source, output);
  if (missing.data || missing.size != 1) {
    return 9;
  }

  if (perimortem_filesystem_file_copy(source, destination)) {
    return 10;
  }

  return 0;
}
