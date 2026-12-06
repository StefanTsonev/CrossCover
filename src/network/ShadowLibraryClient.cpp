#include "ShadowLibraryClient.h"

#include <ArduinoJson.h>
#include <Logging.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>

#include "HttpDownloader.h"
#include "Memory.h"

namespace {
constexpr size_t MAX_SEARCH_RESPONSE_BYTES = 16 * 1024;
constexpr uint32_t MIN_SEARCH_FREE_HEAP = 32 * 1024;
constexpr uint32_t MIN_SEARCH_MAX_ALLOC_HEAP = 16 * 1024;
std::string encodeQuery(const std::string& query) {
  std::string encoded;
  encoded.reserve(query.size() + 8);
  for (const unsigned char c : query) {
    if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
      encoded.push_back(static_cast<char>(c));
    } else if (c == ' ') {
      encoded.push_back('+');
    } else {
      char escaped[4];
      snprintf(escaped, sizeof(escaped), "%%%02X", c);
      encoded += escaped;
    }
  }
  return encoded;
}

}  // namespace

bool ShadowLibraryClient::search(const std::string& query, ShadowLibraryBook* results, const size_t capacity,
                                 size_t& resultCount, bool (*cancel)(void*), void* context) {
  resultCount = 0;
  if (query.empty() || results == nullptr || capacity == 0) return false;
  const std::string url = std::string(BASE_URL) + "/search?q=" + encodeQuery(query);
  LOG_DBG("SHADOW", "Searching: %s", url.c_str());

  const uint32_t freeHeap = ESP.getFreeHeap();
  const uint32_t maxAllocHeap = ESP.getMaxAllocHeap();
  if (freeHeap < MIN_SEARCH_FREE_HEAP || maxAllocHeap < MIN_SEARCH_MAX_ALLOC_HEAP) {
    LOG_ERR("SHADOW", "Insufficient heap for search: free=%u maxAlloc=%u", static_cast<unsigned>(freeHeap),
            static_cast<unsigned>(maxAllocHeap));
    return false;
  }

  auto body = makeUniqueNoThrow<char[]>(MAX_SEARCH_RESPONSE_BYTES + 1);
  if (!body) {
    LOG_ERR("SHADOW", "Failed to allocate %zu byte search response buffer", MAX_SEARCH_RESPONSE_BYTES + 1);
    return false;
  }

  size_t bodySize = 0;
  bool responseTooLarge = false;
  HttpDownloader::DownloadOptions options;
  options.bufferSize = 2048;
  options.transport = HttpDownloader::Transport::WOLFSSL;
  if (cancel) options.shouldCancel = [cancel, context] { return cancel(context); };
  const bool fetched = HttpDownloader::streamUrl(
                           url,
                           [&body, &bodySize, &responseTooLarge](const uint8_t* data, const size_t length) {
                             if (length > MAX_SEARCH_RESPONSE_BYTES - bodySize) {
                               responseTooLarge = true;
                               return false;
                             }
                             std::memcpy(body.get() + bodySize, data, length);
                             bodySize += length;
                             body[bodySize] = '\0';
                             return true;
                           },
                           nullptr, "", "", options) == HttpDownloader::OK;
  if (!fetched) {
    if (responseTooLarge) {
      LOG_ERR("SHADOW", "Search response exceeds %zu byte limit", MAX_SEARCH_RESPONSE_BYTES);
    }
    LOG_ERR("SHADOW", "Relay search request failed");
    return false;
  }
  DynamicJsonDocument doc(8192);
  const DeserializationError error = deserializeJson(doc, body.get());
  if (error) {
    LOG_ERR("SHADOW", "Relay JSON parse failed: %s", error.c_str());
    return false;
  }
  JsonArray books = doc["results"].as<JsonArray>();
  if (books.isNull()) return false;
  for (JsonObject book : books) {
    if (resultCount >= capacity) break;
    const auto bounded = [](std::string& target, const char* value, size_t limit) {
      size_t length = strnlen(value, limit);
      // Avoid leaving the last UTF-8 code point half copied.
      while (length && (static_cast<unsigned char>(value[length]) & 0xc0) == 0x80) --length;
      target.assign(value, length);
    };
    bounded(results[resultCount].title, book["title"] | "", 768);
    bounded(results[resultCount].author, book["author"] | "", 512);
    results[resultCount].year = book["year"] | "";
    results[resultCount].language = book["language"] | "";
    results[resultCount].size = book["size"] | "";
    results[resultCount].downloads = book["downloads"] | "";
    results[resultCount].md5 = book["md5"] | "";
    results[resultCount].coverUrl = book["cover"] | "";
    results[resultCount].format = book["format"] | "epub";
    results[resultCount].detailUrl = book["download"] | "";
    if (!results[resultCount].title.empty() && !results[resultCount].detailUrl.empty()) ++resultCount;
  }
  LOG_DBG("SHADOW", "Relay returned %zu results", resultCount);
  return true;
}

bool ShadowLibraryClient::resolveDownloadUrl(const ShadowLibraryBook& book, std::string& downloadUrl) {
  downloadUrl.clear();
  if (book.detailUrl.empty()) return false;
  // The relay resolves mirrors and may redirect to the file host. The device
  // streams the download and verifies each HTTPS hop before accepting an EPUB.
  downloadUrl = book.detailUrl;
  return true;
}
