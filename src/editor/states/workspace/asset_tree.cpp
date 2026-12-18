#include "editor/states/workspace/asset_tree.hpp"

#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "resources/asset_types.hpp"

namespace mole {

uint32_t AssetTree::find_folder(std::string_view path) const {
  auto it = folder_by_path.find(std::string(path));
  return it != folder_by_path.end() ? it->second : INVALID_INDEX;
}

uint32_t AssetTree::find_file(std::string_view path) const {
  auto it = file_by_path.find(std::string(path));
  return it != file_by_path.end() ? it->second : INVALID_INDEX;
}

std::span<const AssetFolder> AssetTree::children(uint32_t folder) const {
  const AssetFolder& f = folders[folder];
  return std::span<const AssetFolder>(folders).subspan(f.first_child, f.child_count);
}

std::span<const AssetFile> AssetTree::files_in(uint32_t folder) const {
  const AssetFolder& f = folders[folder];
  return std::span<const AssetFile>(files).subspan(f.first_file, f.file_count);
}

uint32_t AssetTree::find_file_of(UUID uuid) const {
  for (uint32_t file = 0; file < files.size(); ++file) {
    for (const AssetRef& ref : cooked_of(file)) {
      if (ref.uuid == uuid) return file;
    }
  }
  return INVALID_INDEX;
}

std::string AssetTree::label_of(UUID uuid) const {
  uint32_t file = find_file_of(uuid);
  if (file == INVALID_INDEX) return uuid.to_string();
  return file_path(file);
}

std::span<const AssetRef> AssetTree::cooked_of(uint32_t file) const {
  const AssetFile& f = files[file];
  return std::span<const AssetRef>(cooked).subspan(f.first_cooked, f.cooked_count);
}

std::string AssetTree::file_path(uint32_t file) const {
  const AssetFile& f = files[file];
  const std::string& folder_path = folders[f.folder].path;
  if (folder_path.empty()) return f.name;
  return folder_path + "/" + f.name;
}

} // mole
