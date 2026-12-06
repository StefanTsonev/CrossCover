#pragma once
#include <ArduinoJson.h>

#include "HalStorage.h"

class PersistableStoreBase {
 public:
  static bool readDocFromFile(const char* path, JsonDocument& doc) {
    FsFile file;
    if (!Storage.openFileForRead("TEST", path, file)) return false;
    const auto error = deserializeJson(doc, file);
    file.close();
    return !error;
  }
  static bool writeDocToFileAtomically(const char* path, const JsonDocument& doc) {
    if (HardcoverTestStorage::failWrite || doc.overflowed()) return false;
    std::string replacement;
    serializeJson(doc, replacement);
    HardcoverTestStorage::records[path] = std::move(replacement);
    ++HardcoverTestStorage::writes;
    return true;
  }
};
