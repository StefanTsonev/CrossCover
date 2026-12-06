#include "HardcoverLinkStorage.h"

#include <FsHelpers.h>
#include <HalStorage.h>
#include <HardcoverCredentialStore.h>
#include <Logging.h>
#include <PersistableStore.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace {
constexpr char LEGACY[] = "/.crosspoint/hardcover_links.json";
constexpr char RECORDS[] = "/.crosspoint/hardcover_links";
constexpr size_t MAX_RECORD = 8192;

void recordPath(const char* path, char (&out)[96]) {
  uint64_t hash = UINT64_C(14695981039346656037);
  for (const auto* p = reinterpret_cast<const uint8_t*>(path); *p; ++p) {
    hash ^= *p;
    hash *= UINT64_C(1099511628211);
  }
  snprintf(out, sizeof(out), "%s/%016llx.json", RECORDS, static_cast<unsigned long long>(hash));
}

bool existsWithBackup(const char* path) {
  if (Storage.exists(path)) return true;
  const std::string backup = std::string(path) + ".bak";
  return Storage.exists(backup.c_str());
}

void scopeSnapshot(JsonDocument& doc) {
  const int userId = HARDCOVER_STORE.getUserId();
  if ((doc["ownerUserId"] | 0) != userId || userId <= 0) {
    for (JsonObject link : doc["links"].as<JsonArray>()) {
      link["lastSyncedStatusId"] = 0;
      link["lastSyncedProgress"] = -1;
      link["lastSyncedRating"] = -1;
      link["lastCheckedAt"] = 0;
    }
  }
  doc["ownerUserId"] = userId;
}

struct BoundedReader {
  FsFile& file;
  size_t remaining = MAX_RECORD;
  int read() {
    if (!remaining) return -1;
    --remaining;
    return file.read();
  }
  size_t readBytes(char* out, size_t count) {
    const int got = file.read(out, std::min(count, remaining));
    if (got <= 0) return 0;
    remaining -= static_cast<size_t>(got);
    return static_cast<size_t>(got);
  }
};

int nonSpace(FsFile& file) {
  int c;
  do c = file.read();
  while (c == ' ' || c == '\n' || c == '\r' || c == '\t');
  return c;
}

// Unlike parsing the array as a JsonDocument, peak JSON memory is independent
// of library size. No same-path reader is reopened while this handle is live.
bool legacyRecords(void* context, HardcoverLinkStorage::Visitor visitor, const char* wanted = nullptr) {
  if (!existsWithBackup(LEGACY)) return true;
  FsFile file;
  const char* source = Storage.exists(LEGACY) ? LEGACY : "/.crosspoint/hardcover_links.json.bak";
  if (!Storage.openFileForRead("HDL", source, file)) return false;
  bool foundArray = false;
  bool ok = nonSpace(file) == '{';
  while (ok && !foundArray) {
    if (nonSpace(file) != '"' || !file.seekSet(file.position() - 1)) {
      ok = false;
      break;
    }
    JsonDocument key;
    BoundedReader reader{file};
    if (deserializeJson(key, reader) || !key.is<const char*>() || nonSpace(file) != ':') {
      ok = false;
      break;
    }
    if (strcmp(key.as<const char*>(), "links") == 0) {
      foundArray = nonSpace(file) == '[';
      ok = foundArray;
    } else {
      key.clear();
      BoundedReader ignored{file};
      if (deserializeJson(key, ignored) || nonSpace(file) != ',') ok = false;
    }
  }
  while (ok && foundArray) {
    const int c = nonSpace(file);
    if (c == ']') {
      ok = nonSpace(file) == '}' && nonSpace(file) == -1;
      break;
    }
    if (c != '{' || !file.seekSet(file.position() - 1)) {
      ok = false;
      break;
    }
    JsonDocument record;
    BoundedReader reader{file};
    if (deserializeJson(record, reader, DeserializationOption::NestingLimit(8)) || !record.is<JsonObject>()) {
      ok = false;
      break;
    }
    const char* path = record["path"] | "";
    if (!path[0] || strlen(path) > 1024) {
      ok = false;
      break;
    }
    char target[96];
    recordPath(path, target);
    if ((!wanted || strcmp(path, wanted) == 0) && !existsWithBackup(target)) {
      JsonDocument wrapped;
      wrapped["links"].to<JsonArray>().add(record.as<JsonObjectConst>());
      scopeSnapshot(wrapped);
      if (wrapped.overflowed() || !visitor(context, wrapped)) {
        ok = false;
        break;
      }
      if (wanted) break;
    }
    const int separator = nonSpace(file);
    if (separator == ']') {
      ok = nonSpace(file) == '}' && nonSpace(file) == -1;
      break;
    }
    if (separator != ',') {
      ok = false;
      break;
    }
  }
  file.close();
  if (!ok) LOG_ERR("HDL", "Legacy link records are unreadable or exceed the record limit");
  return ok;
}

bool readRecord(const char* filePath, JsonDocument& doc) {
  FsFile file;
  const std::string backup = std::string(filePath) + ".bak";
  if (!Storage.openFileForRead("HDL", Storage.exists(filePath) ? filePath : backup.c_str(), file)) return false;
  if (file.size() > MAX_RECORD) {
    file.close();
    LOG_ERR("HDL", "Book link exceeds the record limit");
    return false;
  }
  const auto error = deserializeJson(doc, file, DeserializationOption::NestingLimit(8));
  file.close();
  if (error || doc["links"].size() != 1 || !doc["links"][0]["path"].is<const char*>()) {
    LOG_ERR("HDL", "Could not read book link record");
    return false;
  }
  scopeSnapshot(doc);
  return !doc.overflowed();
}
}  // namespace

bool HardcoverLinkStorage::load(const std::string& path, JsonDocument& doc) {
  if (path.empty() || path.size() > 1024) return false;
  char file[96];
  recordPath(path.c_str(), file);
  if (existsWithBackup(file)) {
    if (!readRecord(file, doc)) return false;
    if (path != (doc["links"][0]["path"] | "")) {
      LOG_ERR("HDL", "Book link path hash collision");
      return false;
    }
    return true;
  }
  const bool ok = legacyRecords(
      &doc, [](void* context, JsonDocument& source) { return static_cast<JsonDocument*>(context)->set(source); },
      path.c_str());
  if (ok) scopeSnapshot(doc);
  return ok;
}

bool HardcoverLinkStorage::save(JsonDocument& doc) {
  const char* path = doc["links"][0]["path"] | "";
  if (!path[0] || doc["links"].size() != 1 || doc.overflowed() || measureJson(doc) > MAX_RECORD) {
    LOG_ERR("HDL", "Refusing incomplete or oversized book link record");
    return false;
  }
  char target[96];
  recordPath(path, target);
  doc["schema"] = 2;
  doc["ownerUserId"] = HARDCOVER_STORE.getUserId();
  if (doc.overflowed() || measureJson(doc) > MAX_RECORD || !Storage.ensureDirectoryExists(RECORDS)) {
    LOG_ERR("HDL", "Could not prepare bounded book link record");
    return false;
  }
  return PersistableStoreBase::writeDocToFileAtomically(target, doc);
}

bool HardcoverLinkStorage::visit(void* context, Visitor visitor) {
  if (!legacyRecords(context, visitor)) return false;
  if (!Storage.exists(RECORDS)) return true;
  auto directory = Storage.open(RECORDS);
  if (!directory || !directory.isDirectory()) {
    directory.close();
    LOG_ERR("HDL", "Could not open book link directory");
    return false;
  }
  bool ok = true;
  for (;;) {
    auto file = directory.openNextFile();
    if (!file) {
      ok = !FsHelpers::directoryIterationFailed(directory);
      file.close();
      break;
    }
    char name[32] = {};
    file.getName(name, sizeof(name));
    const bool regular = !file.isDirectory();
    file.close();
    const size_t length = strlen(name);
    const bool primary = length == 21 && strcmp(name + 16, ".json") == 0;
    const bool backup = length == 25 && strcmp(name + 16, ".json.bak") == 0;
    if (!regular || (!primary && !backup)) continue;
    if (backup) name[21] = '\0';
    char path[96];
    snprintf(path, sizeof(path), "%s/%s", RECORDS, name);
    if (backup && Storage.exists(path)) continue;
    JsonDocument doc;
    if (!readRecord(path, doc) || !visitor(context, doc)) {
      ok = false;
      break;
    }
  }
  directory.close();
  if (!ok) LOG_ERR("HDL", "Book link directory traversal failed");
  return ok;
}
