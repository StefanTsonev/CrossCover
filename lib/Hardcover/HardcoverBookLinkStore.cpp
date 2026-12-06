#include "HardcoverBookLinkStore.h"

#include <ArduinoJson.h>
#include <HalStorage.h>
#include <Logging.h>
#include <PersistableStore.h>

#include <algorithm>
#include <ctime>
#include <utility>

#include "HardcoverClient.h"
#include "HardcoverLinkStorage.h"

HardcoverBookLinkStore HardcoverBookLinkStore::instance;

namespace {
bool loadLinksDocument(JsonDocument& doc, const std::string& path) { return HardcoverLinkStorage::load(path, doc); }

bool saveLinksDocument(JsonDocument& doc) { return HardcoverLinkStorage::save(doc); }

JsonArray ensureLinksArray(JsonDocument& doc) {
  JsonArray links = doc["links"].as<JsonArray>();
  if (links.isNull()) {
    links = doc["links"].to<JsonArray>();
  }
  return links;
}

JsonObject findLink(JsonArray links, const std::string& path) {
  for (JsonObject link : links) {
    const char* storedPath = link["path"] | "";
    if (path == storedPath) return link;
  }
  return JsonObject();
}
}  // namespace

bool HardcoverBookLinkStore::getLink(const std::string& path, HardcoverBookLink& out) const {
  JsonDocument doc;
  if (!loadLinksDocument(doc, path)) return false;

  JsonArray links = doc["links"].as<JsonArray>();
  for (JsonObject link : links) {
    const char* storedPath = link["path"] | "";
    if (path == storedPath) {
      out.path = storedPath;
      out.bookId = link["bookId"] | 0;
      out.editionId = link["editionId"] | 0;
      out.editionPages = link["editionPages"] | 0;
      out.lastSyncedProgress = link["lastSyncedProgress"] | -1;
      out.lastSyncedStatusId = link["lastSyncedStatusId"] | 0;
      out.lastSyncedRating = link["lastSyncedRating"] | -1.0f;
      out.lastCheckedAt = link["lastCheckedAt"] | 0u;
      out.remoteTitle = link["remoteTitle"] | std::string{};
      out.title = link["title"] | std::string("");
      out.pendingStatusId = link["pendingStatusId"] | 0;
      out.pendingProgress = link["pendingProgress"] | -1;
      out.pendingRating = link["pendingRating"] | 0.0f;
      out.pendingLookup = link["pendingLookup"] | std::string("");
      out.pendingLookupAuthor = link["pendingLookupAuthor"] | std::string("");
      return true;  // An unlinked record may still have a queued lookup.
    }
  }
  return false;
}

bool HardcoverBookLinkStore::getPending(std::vector<HardcoverBookLink>& out, std::string_view onlyPath,
                                        size_t* totalChanges) const {
  out.clear();
  out.reserve(onlyPath.empty() ? PENDING_BATCH_SIZE : 1);
  struct Scan {
    std::vector<HardcoverBookLink>& out;
    size_t changes = 0;
    size_t bytes = 0;
  } scan{out};
  const auto collect = [](void* context, JsonDocument& doc) {
    auto& scan = *static_cast<Scan*>(context);
    JsonObjectConst link = doc["links"][0];
    const int status = link["pendingStatusId"] | 0;
    const int progress = link["pendingProgress"] | -1;
    const float rating = link["pendingRating"] | 0.0f;
    const char* lookup = link["pendingLookup"] | "";
    const size_t changes = (status > 0) + (progress >= 0) + (rating > 0) + (lookup[0] != '\0');
    scan.changes += changes;
    if (!changes || scan.out.size() >= PENDING_BATCH_SIZE) return true;
    // A count limit alone is insufficient for long EPUB titles/paths. Bound
    // owned string payloads too, before copying anything into the queue.
    size_t bytes = sizeof(HardcoverBookLink);
    for (const char* key : {"path", "title", "pendingLookup", "pendingLookupAuthor"})
      bytes += strlen(link[key] | "") + 1;
    if (bytes > PENDING_BATCH_BYTES - scan.bytes) {
      if (scan.out.empty()) {
        LOG_ERR("HDL", "Pending book metadata exceeds the memory budget");
        return false;
      }
      return true;
    }
    scan.bytes += bytes;
    HardcoverBookLink pending;
    pending.path = link["path"] | "";
    pending.bookId = link["bookId"] | 0;
    pending.editionId = link["editionId"] | 0;
    pending.editionPages = link["editionPages"] | 0;
    pending.lastSyncedProgress = link["lastSyncedProgress"] | -1;
    pending.lastSyncedStatusId = link["lastSyncedStatusId"] | 0;
    pending.lastSyncedRating = link["lastSyncedRating"] | -1.0f;
    pending.lastCheckedAt = link["lastCheckedAt"] | 0u;
    pending.title = link["title"] | "";
    pending.pendingStatusId = status;
    pending.pendingProgress = progress;
    pending.pendingRating = rating;
    pending.pendingLookup = lookup;
    pending.pendingLookupAuthor = link["pendingLookupAuthor"] | "";
    scan.out.push_back(std::move(pending));
    return true;
  };
  bool ok;
  if (!onlyPath.empty()) {
    JsonDocument doc;
    ok = loadLinksDocument(doc, std::string(onlyPath));
    if (ok && doc["links"].size()) ok = collect(&scan, doc);
  } else
    ok = HardcoverLinkStorage::visit(&scan, collect);
  if (totalChanges) *totalChanges = scan.changes;
  if (!ok) out.clear();
  return ok;
}

bool HardcoverBookLinkStore::setLink(const std::string& path, int bookId, const std::string& title, const int editionId,
                                     const int editionPages) const {
  if (path.empty() || bookId <= 0 || editionId < 0 || editionPages < 0) return false;
  JsonDocument doc;
  if (!loadLinksDocument(doc, path)) {
    LOG_ERR("HDL", "Refusing to replace unreadable link JSON");
    return false;
  }

  JsonArray links = ensureLinksArray(doc);
  JsonObject link = findLink(links, path);
  if (!link.isNull()) {
    if ((link["editionId"] | 0) != editionId) link["lastSyncedProgress"] = -1;
    if ((link["bookId"] | 0) != bookId) {
      link["lastSyncedProgress"] = -1;
      link["lastSyncedStatusId"] = 0;
      link["lastSyncedRating"] = -1;
      link["remoteTitle"] = "";
    }
    link["bookId"] = bookId;
    // A manual book-ID link has no edition. Clear a previous ISBN match so
    // progress cannot silently keep targeting the old edition.
    link["editionId"] = editionId;
    link["editionPages"] = editionPages;
    link["title"] = title;
    if (editionId > 0) link["remoteTitle"] = title;
    link["pendingLookup"] = "";
    link["pendingLookupAuthor"] = "";
    return saveLinksDocument(doc);
  }

  JsonObject newLink = links.add<JsonObject>();
  newLink["path"] = path;
  newLink["bookId"] = bookId;
  newLink["editionId"] = editionId;
  newLink["editionPages"] = editionPages;
  newLink["lastSyncedProgress"] = -1;
  newLink["title"] = title;
  newLink["remoteTitle"] = editionId > 0 ? title : "";
  newLink["pendingStatusId"] = 0;
  newLink["pendingProgress"] = -1;
  newLink["pendingRating"] = 0;
  newLink["pendingLookup"] = "";
  newLink["pendingLookupAuthor"] = "";

  return saveLinksDocument(doc);
}

namespace {
bool updatePendingInt(const std::string& path, const char* key, const int value) {
  JsonDocument doc;
  if (!loadLinksDocument(doc, path)) return false;
  JsonObject link = findLink(ensureLinksArray(doc), path);
  if (link.isNull()) return false;
  link[key] = value;
  return saveLinksDocument(doc);
}

bool queueDesiredInt(const std::string& path, const char* confirmedKey, const char* pendingKey, int value,
                     int clearedValue) {
  JsonDocument doc;
  if (!loadLinksDocument(doc, path)) return false;
  JsonObject link = findLink(ensureLinksArray(doc), path);
  if (link.isNull()) return false;
  const int desired = (link[confirmedKey] | (clearedValue - 1)) == value ? clearedValue : value;
  if ((link[pendingKey] | clearedValue) == desired) return true;
  link[pendingKey] = desired;
  return saveLinksDocument(doc);
}

bool confirmPendingInt(const std::string& path, const char* confirmedKey, const char* pendingKey, int value,
                       int clearedValue) {
  JsonDocument doc;
  if (!loadLinksDocument(doc, path)) return false;
  JsonObject link = findLink(ensureLinksArray(doc), path);
  if (link.isNull()) return false;
  link[confirmedKey] = value;
  if ((link[pendingKey] | clearedValue) == value) link[pendingKey] = clearedValue;
  return saveLinksDocument(doc);
}

}  // namespace

bool HardcoverBookLinkStore::confirmStatus(const std::string& path, int statusId) const {
  return confirmPendingInt(path, "lastSyncedStatusId", "pendingStatusId", statusId, 0);
}

bool HardcoverBookLinkStore::confirmProgress(const std::string& path, int progressPercent) const {
  return confirmPendingInt(path, "lastSyncedProgress", "pendingProgress", progressPercent, -1);
}

bool HardcoverBookLinkStore::confirmRating(const std::string& path, float rating) const {
  JsonDocument doc;
  if (!loadLinksDocument(doc, path)) return false;
  JsonObject link = findLink(ensureLinksArray(doc), path);
  if (link.isNull()) return false;
  link["lastSyncedRating"] = rating;
  if ((link["pendingRating"] | 0.0f) == rating) link["pendingRating"] = 0;
  return saveLinksDocument(doc);
}

bool HardcoverBookLinkStore::prepareBook(const std::string& path, const std::string& title) const {
  if (path.empty()) return false;
  JsonDocument doc;
  if (!loadLinksDocument(doc, path)) return false;
  JsonArray links = ensureLinksArray(doc);
  JsonObject link = findLink(links, path);
  if (!link.isNull()) return true;
  link = links.add<JsonObject>();
  link["path"] = path;
  link["title"] = title;
  link["bookId"] = 0;
  link["pendingProgress"] = -1;
  link["lastSyncedProgress"] = -1;
  return saveLinksDocument(doc);
}

bool HardcoverBookLinkStore::clearPending(const std::string& path) const {
  JsonDocument doc;
  if (!loadLinksDocument(doc, path)) return false;
  JsonObject link = findLink(ensureLinksArray(doc), path);
  if (link.isNull()) return false;
  link["pendingStatusId"] = 0;
  link["pendingProgress"] = -1;
  link["pendingRating"] = 0;
  link["pendingLookup"] = "";
  link["pendingLookupAuthor"] = "";
  return saveLinksDocument(doc);
}

bool HardcoverBookLinkStore::cacheLibrary(const std::vector<HardcoverLibraryBook>& books) const {
  struct Scan {
    const std::vector<HardcoverLibraryBook>& books;
  } scan{books};
  return HardcoverLinkStorage::visit(&scan, [](void* context, JsonDocument& doc) {
    const auto& books = static_cast<Scan*>(context)->books;
    JsonObject link = doc["links"][0];
    const int bookId = link["bookId"] | 0;
    if (bookId <= 0) return true;
    for (const auto& book : books) {
      if (book.bookId != bookId) continue;
      const int expectedEdition = link["editionId"] | 0;
      const bool sameEdition = expectedEdition == 0 || expectedEdition == book.editionId;
      int percent = book.pages > 0 && sameEdition
                        ? static_cast<int>(std::clamp((int64_t(book.progressPages) * 100 + book.pages / 2) / book.pages,
                                                      int64_t(0), int64_t(100)))
                        : -1;
      const int savedPercent = link["lastSyncedProgress"] | -1;
      if (book.pages > 0 && sameEdition && savedPercent >= 0 &&
          (int64_t(book.pages) * savedPercent + 50) / 100 == book.progressPages)
        percent = savedPercent;
      const time_t now = time(nullptr);
      const uint32_t checked = link["lastCheckedAt"] | 0u;
      const bool updateTime = now >= 1735689600 && (checked == 0 || now - checked >= 300);
      if ((link["lastSyncedStatusId"] | 0) == book.statusId && (link["lastSyncedRating"] | -1.0f) == book.rating &&
          book.title == (link["remoteTitle"] | "") && (link["lastSyncedProgress"] | -1) == percent && !updateTime)
        return true;
      link["lastSyncedStatusId"] = book.statusId;
      link["lastSyncedRating"] = book.rating;
      link["remoteTitle"] = book.title;
      link["lastSyncedProgress"] = percent;
      if (updateTime) link["lastCheckedAt"] = static_cast<uint32_t>(now);
      return saveLinksDocument(doc);
    }
    return true;
  });
}

bool HardcoverBookLinkStore::queueStatus(const std::string& path, const int statusId) const {
  if (statusId < 1 || statusId > 5) return false;
  return queueDesiredInt(path, "lastSyncedStatusId", "pendingStatusId", statusId, 0);
}

bool HardcoverBookLinkStore::cacheMissingBook(const std::string& path) const {
  JsonDocument doc;
  if (!loadLinksDocument(doc, path)) return false;
  JsonObject link = findLink(ensureLinksArray(doc), path);
  if (link.isNull()) return false;
  // A scoped, successful empty user_books response is a known removal from
  // the account, not permission to retain the old remote state or local edits.
  link["lastSyncedStatusId"] = 0;
  link["lastSyncedProgress"] = -1;
  link["lastSyncedRating"] = 0;
  const time_t now = time(nullptr);
  link["lastCheckedAt"] = now >= 1735689600 ? static_cast<uint32_t>(now) : 0u;
  return saveLinksDocument(doc);
}

bool HardcoverBookLinkStore::queueFinish(const std::string& path) const {
  return queueStatus(path, 3);  // Finishing a book must not overwrite reading progress.
}

bool HardcoverBookLinkStore::queueProgress(const std::string& path, int progressPercent) const {
  progressPercent = std::max(0, std::min(100, progressPercent));
  return queueDesiredInt(path, "lastSyncedProgress", "pendingProgress", progressPercent, -1);
}

bool HardcoverBookLinkStore::queueRating(const std::string& path, float rating) const {
  if (!(rating >= 0.5f && rating <= 5.0f) || static_cast<int>(rating * 2) != rating * 2) return false;
  JsonDocument doc;
  if (!loadLinksDocument(doc, path)) return false;
  JsonObject link = findLink(ensureLinksArray(doc), path);
  if (link.isNull()) return false;
  const float desired = (link["lastSyncedRating"] | -1.0f) == rating ? 0.0f : rating;
  if ((link["pendingRating"] | 0.0f) == desired) return true;
  link["pendingRating"] = desired;
  return saveLinksDocument(doc);
}

bool HardcoverBookLinkStore::queueLookup(const std::string& path, const std::string& title, const std::string& author,
                                         const std::string& query) const {
  JsonDocument doc;
  if (!loadLinksDocument(doc, path)) return false;
  JsonObject link = findLink(ensureLinksArray(doc), path);
  if (link.isNull()) {
    JsonArray links = ensureLinksArray(doc);
    link = links.add<JsonObject>();
    link["path"] = path;
    link["bookId"] = 0;
    link["editionId"] = 0;
    link["editionPages"] = 0;
    link["lastSyncedProgress"] = -1;
    link["title"] = title;
    link["pendingStatusId"] = 0;
    link["pendingProgress"] = -1;
    link["pendingRating"] = 0;
  }
  link["pendingLookup"] = query.empty() ? title : query;
  link["pendingLookupAuthor"] = author;
  return saveLinksDocument(doc);
}

bool HardcoverBookLinkStore::clearPendingStatus(const std::string& path) const {
  return updatePendingInt(path, "pendingStatusId", 0);
}

bool HardcoverBookLinkStore::clearPendingProgress(const std::string& path) const {
  return updatePendingInt(path, "pendingProgress", -1);
}

bool HardcoverBookLinkStore::clearPendingRating(const std::string& path) const {
  return updatePendingInt(path, "pendingRating", 0);
}

bool HardcoverBookLinkStore::clearPendingLookup(const std::string& path) const {
  JsonDocument doc;
  if (!loadLinksDocument(doc, path)) return false;
  JsonObject link = findLink(ensureLinksArray(doc), path);
  if (link.isNull()) return false;
  link["pendingLookup"] = "";
  link["pendingLookupAuthor"] = "";
  return saveLinksDocument(doc);
}

bool HardcoverBookLinkStore::updateLastSyncedProgress(const std::string& path, int progressPercent) const {
  if (progressPercent < 0) progressPercent = 0;
  if (progressPercent > 100) progressPercent = 100;

  JsonDocument doc;
  if (!loadLinksDocument(doc, path)) return false;

  JsonArray links = ensureLinksArray(doc);
  JsonObject link = findLink(links, path);
  if (!link.isNull()) {
    link["lastSyncedProgress"] = progressPercent;
    return saveLinksDocument(doc);
  }
  return false;
}
