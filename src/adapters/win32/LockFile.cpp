#include "LockFile.hpp"

#include "NativePath.hpp"
#include "ParentDirectory.hpp"
#include "Utf16.hpp"

#include <windows.h>

namespace nenenib::adapters::win32
{
FileHandle held_lock_file(const core::FilePath &lock)
{
    const auto wide = core::to_utf16(lock.text());
    if (!wide || !ensure_parent_directory(wide.value()))
    {
        return FileHandle(INVALID_HANDLE_VALUE);
    }
    return FileHandle(CreateFileW(native_path(wide.value()).c_str(), GENERIC_WRITE, 0, nullptr,
                                  OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr));
}
} // namespace nenenib::adapters::win32
