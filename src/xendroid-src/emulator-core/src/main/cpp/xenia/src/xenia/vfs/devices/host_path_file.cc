/**
 ******************************************************************************
 * Xenia : Xbox 360 Emulator Research Project                                 *
 ******************************************************************************
 * Copyright 2013 Ben Vanik. All rights reserved.                             *
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

#include "xenia/vfs/devices/host_path_file.h"
#include "xenia/base/logging.h"
#include "xenia/base/utf8.h"

#include "xenia/vfs/devices/host_path_entry.h"

namespace xe {
namespace vfs {

HostPathFile::HostPathFile(
    uint32_t file_access, HostPathEntry* entry,
    std::unique_ptr<xe::filesystem::FileHandle> file_handle)
    : File(file_access, entry), file_handle_(std::move(file_handle)) {
  entry->RetainFile();
}

HostPathFile::~HostPathFile() {
  // Closed first, or a delete on Windows can leave the name in place until
  // this handle closes.
  file_handle_.reset();
  entry_->ReleaseFile();
}

void HostPathFile::Destroy() { delete this; }


X_STATUS HostPathFile::ReadSync(std::span<uint8_t> buffer, size_t byte_offset,
                                size_t* out_bytes_read) {
  if (!(file_access_ &
        (FileAccess::kGenericRead | FileAccess::kFileReadData))) {
    return X_STATUS_ACCESS_DENIED;
  }

  auto* host_entry = static_cast<HostPathEntry*>(entry_);
  const bool is_dlc_archive =
      xe::utf8::equal_case(
          xe::path_to_utf8(host_entry->host_path().filename()),
          "dlc_main.big");

  if (is_dlc_archive) {
    XELOGI("DLC AUDIT: Archive READ attempt: offset={}, requested={}",
           byte_offset, buffer.size());
  }

  const bool read_success =
      file_handle_->Read(byte_offset, buffer.data(), buffer.size(),
                         out_bytes_read);

  if (is_dlc_archive) {
    XELOGI("DLC AUDIT: Archive READ result: success={}, bytes_read={}",
           read_success, out_bytes_read ? *out_bytes_read : 0);
  }

  return read_success ? X_STATUS_SUCCESS : X_STATUS_END_OF_FILE;
}


X_STATUS HostPathFile::WriteSync(std::span<const uint8_t> buffer,
                                 size_t byte_offset,
                                 size_t* out_bytes_written) {
  if (!(file_access_ & (FileAccess::kGenericWrite | FileAccess::kFileWriteData |
                        FileAccess::kFileAppendData))) {
    return X_STATUS_ACCESS_DENIED;
  }

  if (file_handle_->Write(byte_offset, buffer.data(), buffer.size(),
                          out_bytes_written)) {
    return X_STATUS_SUCCESS;
  } else {
    return X_STATUS_END_OF_FILE;
  }
}

X_STATUS HostPathFile::SetLength(size_t length) {
  if (!(file_access_ &
        (FileAccess::kGenericWrite | FileAccess::kFileWriteData))) {
    return X_STATUS_ACCESS_DENIED;
  }

  if (file_handle_->SetLength(length)) {
    return X_STATUS_SUCCESS;
  } else {
    return X_STATUS_END_OF_FILE;
  }
}

}  // namespace vfs
}  // namespace xe
