#pragma once
#include <HalStorage.h>
namespace FsHelpers {
inline bool directoryIterationFailed(const FsFile& directory) { return directory.iterationFailed(); }
}  // namespace FsHelpers
