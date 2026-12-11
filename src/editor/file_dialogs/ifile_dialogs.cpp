#include "editor/ifile_dialogs.hpp"

#include <memory>
#include <utility>

#include "osal/iwindow.hpp"
#include "utils/result.hpp"

#ifdef MOLE_PLATFORM_WINDOWS
#include "win32_file_dialogs.hpp"
#endif

namespace mole {

Result<std::unique_ptr<IFileDialogs>> IFileDialogs::create(const IWindow& owner) {
#ifdef MOLE_PLATFORM_WINDOWS
  MOLE_TRY_ASSIGN(std::unique_ptr<Win32FileDialogs> dialogs, Win32FileDialogs::create(owner.get_native_handle()));
  return std::unique_ptr<IFileDialogs>(std::move(dialogs));
#else
  (void)owner;
  return mole::fail("File dialogs are not supported on this platform");
#endif
}

} // mole
