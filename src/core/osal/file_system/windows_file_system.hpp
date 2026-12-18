#pragma once

#include "osal/ifile_system.hpp"

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "utils/result.hpp"

namespace mole {

class WindowsFileSystem : public IFileSystem {
  friend class IFileSystem;

public:
  ~WindowsFileSystem() override = default;

  void mount(std::string_view prefix, const std::filesystem::path& physical_path) override;
  Result<void> mount_from_virtual(std::string_view prefix, std::string_view virtual_path) override;
  Result<std::filesystem::path> resolve(std::string_view virtual_path) const override;
  std::filesystem::path get_executable_dir() const override;

  Result<std::vector<uint8_t>> read_bytes(std::string_view path) override;
  Result<void> write_bytes(std::string_view path, const std::vector<uint8_t>& data) override;
  Result<std::vector<uint8_t>> read_chunk(std::string_view path, uint64_t offset, uint64_t size) override;
  Result<void> remove(std::string_view virtual_path) override;
  Result<void> make_file(std::string_view virtual_path) override;
  Result<void> rename(std::string_view from_virtual_path, std::string_view to_virtual_path) override;
  Result<void> make_dirs(std::string_view virtual_path) override;
  Result<bool> exists(std::string_view virtual_path) const override;
  Result<bool> is_file(std::string_view virtual_path) const override;
  Result<bool> is_dir(std::string_view virtual_path) const override;
  Result<std::vector<DirEntry>> list_dir(std::string_view virtual_path) const override;
  Result<uint64_t> get_file_size(std::string_view path) const override;

private:
  explicit WindowsFileSystem();

  std::unordered_map<std::string, std::filesystem::path> mount_points;
};

} // mole
