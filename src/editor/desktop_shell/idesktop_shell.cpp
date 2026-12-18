#include "editor/idesktop_shell.hpp"

#include <memory>
#include <utility>

#include "osal/iwindow.hpp"
#include "utils/result.hpp"

#ifdef MOLE_PLATFORM_WINDOWS
#include "win32_desktop_shell.hpp"
#endif

namespace mole {

Result<std::unique_ptr<IDesktopShell>> IDesktopShell::create(const IWindow& owner) {
#ifdef MOLE_PLATFORM_WINDOWS
  MOLE_TRY_ASSIGN(std::unique_ptr<Win32DesktopShell> shell, Win32DesktopShell::create(owner.get_native_handle()));
  return std::unique_ptr<IDesktopShell>(std::move(shell));
#else
  (void)owner;
  return mole::fail("Desktop shell is not supported on this platform");
#endif
}

} // mole
