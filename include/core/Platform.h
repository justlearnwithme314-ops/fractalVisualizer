// Platform.h - Paths and native dialogs

#pragma once

#include <string>
#include <vector>

namespace Fractal {
namespace Platform {

// Folder containing the executable (UTF-8, no trailing slash)
std::string executableDir();

// Resolve a path: absolute paths unchanged; relative paths are tried against the
// current directory first, then the executable directory.
std::string resolvePath(const std::string& path);

// Native dialogs. filter format: "Images|*.png;*.jpg|All files|*.*"
// Return empty string when cancelled.
std::string openFileDialog(const std::string& title, const std::string& filter);
std::string saveFileDialog(const std::string& title, const std::string& filter, const std::string& defaultExt);
std::string pickFolderDialog(const std::string& title);

// Files in a folder (non-recursive) whose extension (lower-case, with dot) is in `exts`,
// sorted by name.
std::vector<std::string> listFiles(const std::string& folder, const std::vector<std::string>& exts);

} // namespace Platform
} // namespace Fractal
