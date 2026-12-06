#pragma once
#include <algorithm>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace HardcoverTestStorage {
inline std::string file;
inline std::map<std::string, std::string> records;
inline bool failWrite = false;
inline int writes = 0;
inline int reads = 0;
inline size_t largestRecord = 0;
inline constexpr const char* legacy = "/.crosspoint/hardcover_links.json";
inline void reset() {
  file.clear();
  records.clear();
  failWrite = false;
  writes = reads = 0;
  largestRecord = 0;
}
}  // namespace HardcoverTestStorage

class FsFile {
 public:
  bool valid = false, directory = false;
  std::string data, name;
  size_t cursor = 0;
  std::vector<std::string> children;
  int read() { return cursor < data.size() ? static_cast<unsigned char>(data[cursor++]) : -1; }
  int read(void* out, size_t count) {
    count = std::min(count, data.size() - cursor);
    memcpy(out, data.data() + cursor, count);
    cursor += count;
    return static_cast<int>(count);
  }
  size_t readBytes(char* out, size_t count) { return read(out, count); }
  size_t position() const { return cursor; }
  bool seekSet(size_t pos) {
    if (pos > data.size()) return false;
    cursor = pos;
    return true;
  }
  size_t size() const { return data.size(); }
  int available() const { return cursor < data.size(); }
  bool close() {
    valid = false;
    return true;
  }
  bool isDirectory() const { return directory; }
  bool iterationFailed() const { return false; }
  operator bool() const { return valid; }
  size_t getName(char* out, size_t length) const {
    const std::string basename = name.substr(name.find_last_of('/') + 1);
    const size_t count = std::min(length - 1, basename.size());
    memcpy(out, basename.data(), count);
    out[count] = 0;
    return count;
  }
  FsFile openNextFile() {
    FsFile child;
    if (cursor < children.size()) {
      child.valid = true;
      child.name = children[cursor++];
    }
    return child;
  }
};

struct TestStorage {
  bool exists(const char* path) const {
    using namespace HardcoverTestStorage;
    if (std::string(path) == legacy) return !file.empty();
    if (std::string(path) == "/.crosspoint/hardcover_links") return !records.empty();
    return records.contains(path);
  }
  bool ensureDirectoryExists(const char*) const { return true; }
  FsFile open(const char* path) const {
    FsFile out;
    out.valid = true;
    out.directory = true;
    for (const auto& [name, content] : HardcoverTestStorage::records)
      if (name.starts_with(std::string(path) + "/")) out.children.push_back(name);
    return out;
  }
  bool openFileForRead(const char*, const char* path, FsFile& out) const {
    using namespace HardcoverTestStorage;
    if (!exists(path)) return false;
    ++reads;
    out.valid = true;
    out.name = path;
    out.data = std::string(path) == legacy ? file : records.at(path);
    if (std::string(path) != legacy) largestRecord = std::max(largestRecord, out.data.size());
    return true;
  }
};
inline TestStorage Storage;
