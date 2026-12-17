#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "utils/result.hpp"

namespace mole {

/** @brief Kind of a directory entry. LINK is a directory that is a reparse point (junction/symlink); don't descend into it. */
enum class EDirEntryType : uint8_t {
  FILE,
  DIRECTORY,
  LINK
};

/** @brief One entry of a non-recursive directory listing. */
struct DirEntry {
  /** @brief UTF-8 file name only (no directory part). */
  std::string name;
  /** @brief Kind of the entry. */
  EDirEntryType type;
  /** @brief Size in bytes, 0 for directories. */
  uint64_t size;
  /** @brief Opaque, platform-specific tick count; only meaningful for equality comparison. */
  uint64_t last_write_time;
};

class IFileSystem {
public:
  explicit IFileSystem() = default;
  virtual ~IFileSystem() = default;

  /**
   * @brief Gets the executable directory.
   */
  virtual std::filesystem::path get_executable_dir() const = 0;

  /**
   * @brief Mounts a prefix for usage in virtual paths. It can be then used as "prefix://"
   * @param prefix The prefix to mount
   * @param physical_path The physical path to the directory it should be translated to
   */
  virtual void mount(std::string_view prefix, const std::filesystem::path& physical_path) = 0;

  /**
   * @brief Mounts a prefix for usage in virtual paths pointing to another virtual path.
   * @param prefix The prefix to mount
   * @param virtual_path The virtual path (e.g. "exe://engine_data/editor") to translate to
   */
  virtual Result<void> mount_from_virtual(std::string_view prefix, std::string_view virtual_path) = 0;

  /**
   * @brief Resolves virtual path starting with "mounted_prefix://".
   * This doesn't check if the path actually exists, just translates virtual path to std::filesystem::path
   * @return Resolved path for the given virtual path.
   */
  virtual Result<std::filesystem::path> resolve(std::string_view virtual_path) const = 0;

  /**
   * @brief Reads the bytes from the given path.
   * @return The read bytes, failed Result if the file could not be read from.
   */
  virtual Result<std::vector<uint8_t>> read_bytes(std::string_view virtual_path) = 0;

  /**
   * @brief Writes the given bytes to the given path.
   * @return Result, failed if the file could not be written to.
   */
  virtual Result<void> write_bytes(std::string_view virtual_path, const std::vector<uint8_t>& data) = 0;

  /**
   * @brief Reads a specific chunk of bytes from the file.
   * @param offset Byte offset from the start of the file.
   * @param size Number of bytes to read.
   * @return Result, failed if the file could not be written to.
   */
  virtual Result<std::vector<uint8_t>> read_chunk(std::string_view virtual_path, uint64_t offset, uint64_t size) = 0;

  virtual Result<void> remove(std::string_view virtual_path) = 0;
  virtual Result<void> make_file(std::string_view virtual_path) = 0;

  /**
   * @brief Renames or moves a file or directory. Never replaces anything: fails if the destination already exists
   * (a case-only rename of the same entry is allowed). Both paths must be on the same volume.
   */
  virtual Result<void> rename(std::string_view from_virtual_path, std::string_view to_virtual_path) = 0;

  /** @brief Creates a directory and any missing parents. A directory that already exists is not a failure. */
  virtual Result<void> make_dirs(std::string_view virtual_path) = 0;

  virtual Result<bool> exists(std::string_view virtual_path) const = 0;
  virtual Result<bool> is_file(std::string_view virtual_path) const = 0;
  virtual Result<bool> is_dir(std::string_view virtual_path) const = 0;

  /**
   * @brief Lists the direct children of a directory (non-recursive, excludes "." and "..", unsorted).
   * @return Failed Result if the path can't be resolved, doesn't exist, or isn't a directory.
   */
  virtual Result<std::vector<DirEntry>> list_dir(std::string_view virtual_path) const = 0;

  /**
   * @return The size of the file in bytes. Failed Result if the file could not be read from.
   */
  virtual Result<uint64_t> get_file_size(std::string_view virtual_path) const = 0;

  /**
   * @brief Factory method to create the specific implementation. Note that this also mounts exe:// to the executable
   * dir.
   */
  static Result<std::unique_ptr<IFileSystem>> create();
};

} // mole
