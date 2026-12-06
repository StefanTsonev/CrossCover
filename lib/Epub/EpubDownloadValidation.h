#pragma once
#include <string>

namespace EpubDownloadValidation {
// Checks the container, complete package XML, reading spine and first content
// member without creating reader caches or loading the whole archive.
bool validate(const std::string& path);
}  // namespace EpubDownloadValidation
