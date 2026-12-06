#include "HardcoverClient.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <HalClock.h>
#ifdef SIMULATOR
#include <ArduinoJsonStringCompat.h>
#endif
#include <Logging.h>
#include <Memory.h>
#include <WiFi.h>
#ifdef SIMULATOR
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#else
#include <SecureHttpClient.h>
#endif

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>

#include "HardcoverCredentialStore.h"
#include "HardcoverTls.h"
#include "Isbn.h"

int HardcoverClient::lastHttpCode = 0;
int HardcoverClient::lastTransportError = 0;

namespace {
constexpr char API_URL[] = "https://api.hardcover.app/v1/graphql";
constexpr uint32_t MIN_HEAP_FOR_TLS = 55000;
constexpr uint32_t MIN_MAX_ALLOC_FOR_TLS = 24000;
char lastErrorDetailBuffer[96] = "";

struct UserBookRecord {
  int id = 0;
  int editionId = 0;
  int pages = 0;
  int readId = 0;
  int statusId = 0;
};
// One foreground session owns one small snapshot and one TLS connection.
// No book collection or response body is retained between requests.
UserBookRecord sessionRecord;
int sessionBookId = 0;
int sessionUserId = 0;
#ifndef SIMULATOR
std::unique_ptr<freeink::SecureHttpClient> sessionHttp;
#endif

void setLastErrorDetail(const char* detail) {
  snprintf(lastErrorDetailBuffer, sizeof(lastErrorDetailBuffer), "%s", detail ? detail : "");
}

void setLastErrorDetail(const char* prefix, int httpCode, int transportError) {
  if (transportError < 0) {
    setLastErrorDetail("TLS connection failed");
    return;
  }
  snprintf(lastErrorDetailBuffer, sizeof(lastErrorDetailBuffer), "%s http=%d err=%d", prefix, httpCode, transportError);
}

void copyBodyPreview(const char* body, char* preview, const size_t previewSize) {
  if (!preview || previewSize == 0) return;
  size_t i = 0;
  if (body) {
    for (; i < previewSize - 1 && body[i] != '\0'; i++) {
      const char c = body[i];
      preview[i] = (c == '\r' || c == '\n' || c == '\t') ? ' ' : c;
    }
  }
  preview[i] = '\0';
}

bool appendGraphqlStringLiteral(char* out, size_t outSize, size_t& pos, const char* text) {
  if (pos >= outSize || outSize - pos < 3) return false;
  out[pos++] = '"';
  if (text) {
    for (size_t i = 0; text[i] != '\0'; i++) {
      const char c = text[i];
      const bool needsEscape = c == '"' || c == '\\';
      const size_t needed = needsEscape ? 2 : 1;
      if (needed > outSize - pos - 2) return false;
      if (needsEscape) out[pos++] = '\\';
      out[pos++] = c;
    }
  }
  if (outSize - pos < 2) return false;
  out[pos++] = '"';
  out[pos] = '\0';
  return true;
}

bool hasGraphqlErrors(const JsonDocument& doc) {
  JsonArrayConst errors = doc["errors"].as<JsonArrayConst>();
  return !errors.isNull() && errors.size() > 0;
}

void setGraphqlErrorDetail(const JsonDocument& doc, const char* fallback) {
  const char* message = doc["errors"][0]["message"].as<const char*>();
  if (message && message[0] != '\0') {
    setLastErrorDetail(message);
    return;
  }
  setLastErrorDetail(fallback);
}

HardcoverClient::Error postGraphql(const char* query, String& responseBody);

HardcoverClient::Error parseAuth(const char* body) {
  JsonDocument doc;
  const DeserializationError jsonError = deserializeJson(doc, body ? body : "");
  if (jsonError) {
    char preview[80];
    copyBodyPreview(body, preview, sizeof(preview));
    LOG_ERR("HDC", "Auth JSON parse failed: %s preview=\"%s\"", jsonError.c_str(), preview);
    setLastErrorDetail("JSON parse failed");
    return HardcoverClient::JSON_ERROR;
  }
  if (hasGraphqlErrors(doc)) {
    char preview[80];
    copyBodyPreview(body, preview, sizeof(preview));
    LOG_ERR("HDC", "Auth GraphQL error preview=\"%s\"", preview);
    setGraphqlErrorDetail(doc, "GraphQL auth error");
    return HardcoverClient::API_ERROR;
  }
  JsonVariantConst meValue = doc["data"]["me"];
  JsonObjectConst me = meValue.is<JsonArrayConst>() ? meValue[0].as<JsonObjectConst>() : meValue.as<JsonObjectConst>();
  const int id = me["id"] | 0;
  const char* username = me["username"] | "";
  if (id <= 0) {
    LOG_ERR("HDC", "Auth response did not include me.id");
    setLastErrorDetail("Auth response missing user");
    return HardcoverClient::AUTH_FAILED;
  }
  const int previousUserId = HARDCOVER_STORE.getUserId();
  const std::string previousUsername = HARDCOVER_STORE.getUsername();
  HARDCOVER_STORE.setUserInfo(id, username);
  if (!HARDCOVER_STORE.saveToFile()) {
    HARDCOVER_STORE.setUserInfo(previousUserId, previousUsername);
    LOG_ERR("HDC", "Authentication succeeded but credentials could not be saved");
    setLastErrorDetail("Could not save authenticated user to SD card");
    return HardcoverClient::STORAGE_ERROR;
  }
  return HardcoverClient::OK;
}

HardcoverClient::Error parseOk(const char* body) {
  JsonDocument doc;
  const DeserializationError jsonError = deserializeJson(doc, body ? body : "");
  if (jsonError) {
    char preview[80];
    copyBodyPreview(body, preview, sizeof(preview));
    LOG_ERR("HDC", "Mutation JSON parse failed: %s preview=\"%s\"", jsonError.c_str(), preview);
    setLastErrorDetail("JSON parse failed");
    return HardcoverClient::JSON_ERROR;
  }
  if (hasGraphqlErrors(doc)) {
    char preview[80];
    copyBodyPreview(body, preview, sizeof(preview));
    LOG_ERR("HDC", "Mutation GraphQL error preview=\"%s\"", preview);
    setGraphqlErrorDetail(doc, "GraphQL mutation error");
    return HardcoverClient::API_ERROR;
  }
  // Hardcover mutations may report a rejected operation inside the mutation
  // payload while the GraphQL transport itself succeeds with HTTP 200.
  JsonObjectConst data = doc["data"].as<JsonObjectConst>();
  if (data.isNull() || data.size() == 0) {
    LOG_ERR("HDC", "Mutation response has no confirmation payload");
    setLastErrorDetail("Hardcover did not confirm the update");
    return HardcoverClient::API_ERROR;
  }
  for (JsonPairConst field : data) {
    JsonObjectConst payload = field.value().as<JsonObjectConst>();
    const char* operationError = payload["error"].as<const char*>();
    JsonArrayConst operationErrors = payload["errors"].as<JsonArrayConst>();
    if ((operationError && operationError[0] != '\0') || (!operationErrors.isNull() && operationErrors.size() > 0)) {
      setLastErrorDetail(operationError && operationError[0] ? operationError : "Hardcover rejected the update");
      return HardcoverClient::API_ERROR;
    }
    if (payload.isNull() || payload["id"].as<int>() <= 0) {
      setLastErrorDetail("Hardcover did not confirm the update");
      return HardcoverClient::API_ERROR;
    }
  }
  return HardcoverClient::OK;
}

HardcoverClient::Error parseUserBookRecord(const char* body, UserBookRecord& outRecord) {
  outRecord = {};
  JsonDocument doc;
  const DeserializationError jsonError = deserializeJson(doc, body ? body : "");
  if (jsonError) {
    char preview[80];
    copyBodyPreview(body, preview, sizeof(preview));
    LOG_ERR("HDC", "User book lookup JSON parse failed: %s preview=\"%s\"", jsonError.c_str(), preview);
    setLastErrorDetail("JSON parse failed");
    return HardcoverClient::JSON_ERROR;
  }
  if (hasGraphqlErrors(doc)) {
    char preview[80];
    copyBodyPreview(body, preview, sizeof(preview));
    LOG_ERR("HDC", "User book lookup GraphQL error preview=\"%s\"", preview);
    setGraphqlErrorDetail(doc, "GraphQL user book lookup error");
    return HardcoverClient::API_ERROR;
  }

  if (!doc["data"]["user_books"].is<JsonArray>()) {
    setLastErrorDetail("User book response missing array");
    return HardcoverClient::API_ERROR;
  }
  JsonObject userBook = doc["data"]["user_books"][0];
  outRecord.id = userBook["id"] | 0;
  outRecord.statusId = userBook["status_id"] | 0;
  outRecord.editionId = userBook["edition_id"] | 0;
  outRecord.pages = userBook["book"]["pages"] | 0;
  JsonArrayConst reads = userBook["user_book_reads"].as<JsonArrayConst>();
  if (!reads.isNull() && reads.size() > 0) {
    outRecord.readId = reads[0]["id"] | 0;
    outRecord.editionId = reads[0]["edition_id"] | outRecord.editionId;
    const int editionPages = reads[0]["edition"]["pages"] | 0;
    // A known reading edition with no page count must not inherit the book's
    // generic page count: that could send progress for a different edition.
    if (outRecord.editionId > 0 || editionPages > 0) outRecord.pages = editionPages;
  }
  return HardcoverClient::OK;
}

HardcoverClient::Error parseLibrary(const char* body, std::vector<HardcoverLibraryBook>& outBooks) {
  JsonDocument doc;
  const DeserializationError jsonError = deserializeJson(doc, body ? body : "");
  if (jsonError) {
    char preview[80];
    copyBodyPreview(body, preview, sizeof(preview));
    LOG_ERR("HDC", "Library JSON parse failed: %s preview=\"%s\"", jsonError.c_str(), preview);
    setLastErrorDetail("JSON parse failed");
    return HardcoverClient::JSON_ERROR;
  }
  if (hasGraphqlErrors(doc)) {
    char preview[80];
    copyBodyPreview(body, preview, sizeof(preview));
    LOG_ERR("HDC", "Library GraphQL error preview=\"%s\"", preview);
    setGraphqlErrorDetail(doc, "GraphQL library error");
    return HardcoverClient::API_ERROR;
  }

  JsonArray books = doc["data"]["user_books"].as<JsonArray>();
  if (books.isNull()) {
    setLastErrorDetail("Library response missing array");
    return HardcoverClient::API_ERROR;
  }
  outBooks.clear();
  outBooks.reserve(books.size());
  for (JsonObject item : books) {
    HardcoverLibraryBook book;
    book.userBookId = item["id"] | 0;
    book.statusId = item["status_id"] | 0;
    book.rating = item["rating"] | 0.0f;
    JsonArray reads = item["user_book_reads"].as<JsonArray>();
    if (!reads.isNull() && reads.size() > 0) {
      book.readId = reads[0]["id"] | 0;
      book.progressPages = reads[0]["progress_pages"] | 0;
    }
    JsonObject bookObj = item["book"];
    book.bookId = bookObj["id"] | 0;
    book.title = bookObj["title"] | std::string("");
    book.pages = bookObj["pages"] | 0;
    if (!reads.isNull() && reads.size() > 0) {
      book.editionId = reads[0]["edition_id"] | 0;
      const int editionPages = reads[0]["edition"]["pages"] | 0;
      if (book.editionId > 0 || editionPages > 0) book.pages = editionPages;
    }
    outBooks.push_back(std::move(book));
  }
  return HardcoverClient::OK;
}

int parseBookId(JsonVariantConst value) {
  if (value.is<int>()) return value.as<int>();
  if (value.is<const char*>()) return std::atoi(value.as<const char*>());
  return 0;
}

bool appendSearchIds(char* out, size_t outSize, size_t& pos, JsonArrayConst ids, int& appendedCount) {
  if (pos >= outSize) return false;
  out[pos++] = '[';
  appendedCount = 0;
  for (JsonVariantConst idValue : ids) {
    const int id = parseBookId(idValue);
    if (id <= 0) continue;
    const int written = snprintf(out + pos, outSize - pos, "%s%d", appendedCount > 0 ? "," : "", id);
    if (written <= 0 || static_cast<size_t>(written) >= outSize - pos) return false;
    pos += static_cast<size_t>(written);
    appendedCount++;
  }
  if (pos >= outSize) return false;
  out[pos++] = ']';
  out[pos] = '\0';
  return appendedCount > 0;
}

bool containsIgnoreCase(const char* text, const char* needle) {
  if (!text || !needle || needle[0] == '\0') return false;
  const size_t needleLen = strlen(needle);
  for (size_t i = 0; text[i] != '\0'; i++) {
    size_t j = 0;
    while (j < needleLen && text[i + j] != '\0' &&
           std::tolower(static_cast<unsigned char>(text[i + j])) ==
               std::tolower(static_cast<unsigned char>(needle[j]))) {
      j++;
    }
    if (j == needleLen) return true;
  }
  return false;
}

bool looksLikeSetTitle(const char* title, const bool compilation) {
  if (compilation) return true;
  return containsIgnoreCase(title, " box set") || containsIgnoreCase(title, "boxed set") ||
         containsIgnoreCase(title, "4 books") || containsIgnoreCase(title, " collection") ||
         containsIgnoreCase(title, " bundle");
}

bool normalizeTitleToken(const char c, char* out, size_t outSize, size_t& pos, bool& pendingSpace) {
  if (pos + 1 >= outSize) return false;
  const unsigned char uc = static_cast<unsigned char>(c);
  if (std::isalnum(uc)) {
    if (pendingSpace && pos > 0) {
      out[pos++] = ' ';
      if (pos + 1 >= outSize) return false;
    }
    out[pos++] = static_cast<char>(std::tolower(uc));
    pendingSpace = false;
  } else if (c == ':' || c == '-' || c == '(' || c == '[') {
    return false;
  } else if (pos > 0) {
    pendingSpace = true;
  }
  out[pos] = '\0';
  return true;
}

void normalizeTitle(const char* title, char* out, size_t outSize) {
  if (!out || outSize == 0) return;
  out[0] = '\0';
  if (!title) return;
  size_t pos = 0;
  bool pendingSpace = false;
  for (size_t i = 0; title[i] != '\0'; i++) {
    if (!normalizeTitleToken(title[i], out, outSize, pos, pendingSpace)) {
      break;
    }
  }
  while (pos > 0 && out[pos - 1] == ' ') {
    pos--;
  }
  out[pos] = '\0';
}

bool titlesMatchClosely(const char* expectedTitle, const char* candidateTitle) {
  if (!expectedTitle || expectedTitle[0] == '\0') return true;
  char expected[96];
  char candidate[96];
  normalizeTitle(expectedTitle, expected, sizeof(expected));
  normalizeTitle(candidateTitle, candidate, sizeof(candidate));
  if (expected[0] == '\0' || candidate[0] == '\0') return false;
  const size_t expectedLen = strlen(expected);
  const size_t candidateLen = strlen(candidate);
  const size_t prefixLen = std::min(expectedLen, candidateLen);
  if (prefixLen < 5) return false;
  return strncmp(expected, candidate, prefixLen) == 0 || strstr(candidate, expected) != nullptr ||
         strstr(expected, candidate) != nullptr;
}

HardcoverClient::Error parseBookSearch(const char* body, const char* expectedTitle,
                                       std::vector<HardcoverBookSearchResult>& outBooks, const int limit) {
  outBooks.clear();
  JsonDocument doc;
  JsonDocument filter;
  filter["data"]["search"]["ids"][0] = true;
  filter["errors"][0]["message"] = true;
  const DeserializationError jsonError = deserializeJson(doc, body ? body : "", DeserializationOption::Filter(filter));
  if (jsonError) {
    char preview[80];
    copyBodyPreview(body, preview, sizeof(preview));
    LOG_ERR("HDC", "Book search JSON parse failed: %s preview=\"%s\"", jsonError.c_str(), preview);
    if (jsonError == DeserializationError::NoMemory) {
      setLastErrorDetail("Search response too large");
      return HardcoverClient::LOW_MEMORY;
    }
    setLastErrorDetail("Invalid search response");
    return body && body[0] == '\0' ? HardcoverClient::SERVER_ERROR : HardcoverClient::JSON_ERROR;
  }
  if (hasGraphqlErrors(doc)) {
    char preview[80];
    copyBodyPreview(body, preview, sizeof(preview));
    LOG_ERR("HDC", "Book search GraphQL error preview=\"%s\"", preview);
    setGraphqlErrorDetail(doc, "GraphQL search error");
    return HardcoverClient::API_ERROR;
  }

  JsonArrayConst ids = doc["data"]["search"]["ids"].as<JsonArrayConst>();
  if (ids.isNull() || ids.size() == 0) {
    setLastErrorDetail("No matching book found");
    return HardcoverClient::API_ERROR;
  }

  char query[384];
  size_t pos = 0;
  const int prefixLen = snprintf(query, sizeof(query), "query { books(where: {id: {_in: ");
  if (prefixLen <= 0 || static_cast<size_t>(prefixLen) >= sizeof(query)) return HardcoverClient::LOW_MEMORY;
  pos = static_cast<size_t>(prefixLen);
  int idCount = 0;
  if (!appendSearchIds(query, sizeof(query), pos, ids, idCount)) return HardcoverClient::LOW_MEMORY;
  const int suffixLen =
      snprintf(query + pos, sizeof(query) - pos, "}}, limit: %d) { id title compilation } }", idCount);
  if (suffixLen <= 0 || static_cast<size_t>(suffixLen) >= sizeof(query) - pos) return HardcoverClient::LOW_MEMORY;

  String detailsBody;
  HardcoverClient::Error err = postGraphql(query, detailsBody);
  if (err != HardcoverClient::OK) return err;

  JsonDocument detailsDoc;
  JsonDocument detailsFilter;
  detailsFilter["data"]["books"][0]["id"] = true;
  detailsFilter["data"]["books"][0]["title"] = true;
  detailsFilter["data"]["books"][0]["compilation"] = true;
  detailsFilter["errors"][0]["message"] = true;
  const DeserializationError detailsJsonError =
      deserializeJson(detailsDoc, detailsBody.c_str(), DeserializationOption::Filter(detailsFilter));
  if (detailsJsonError) {
    setLastErrorDetail("Invalid book detail response");
    return HardcoverClient::JSON_ERROR;
  }
  if (hasGraphqlErrors(detailsDoc)) {
    setGraphqlErrorDetail(detailsDoc, "GraphQL book detail error");
    return HardcoverClient::API_ERROR;
  }

  JsonArrayConst books = detailsDoc["data"]["books"].as<JsonArrayConst>();
  for (JsonVariantConst idValue : ids) {
    const int id = parseBookId(idValue);
    for (JsonObjectConst book : books) {
      const int bookId = book["id"] | 0;
      const char* title = book["title"] | "";
      const bool compilation = book["compilation"] | false;
      if (bookId == id && !looksLikeSetTitle(title, compilation)) {
        HardcoverBookSearchResult result;
        result.bookId = id;
        result.title = title;
        const auto insertionPoint =
            std::find_if(outBooks.begin(), outBooks.end(), [&](const HardcoverBookSearchResult& existing) {
              return !titlesMatchClosely(expectedTitle, existing.title.c_str());
            });
        outBooks.insert(insertionPoint, result);
        break;
      }
    }
    if (static_cast<int>(outBooks.size()) >= limit) break;
  }

  if (outBooks.empty()) {
    setLastErrorDetail("No matching book found");
    return HardcoverClient::API_ERROR;
  }
  return HardcoverClient::OK;
}

HardcoverClient::Error parseBookSearch(const char* body, const char* expectedTitle,
                                       HardcoverBookSearchResult& outBook) {
  std::vector<HardcoverBookSearchResult> books;
  const HardcoverClient::Error err = parseBookSearch(body, expectedTitle, books, 1);
  if (err != HardcoverClient::OK) return err;
  outBook = books[0];
  return HardcoverClient::OK;
}

String makeBody(const char* query) {
  JsonDocument doc;
  doc["query"] = query;
  String body;
  if (doc.overflowed() || serializeJson(doc, body) != measureJson(doc)) {
    LOG_ERR("HDC", "Could not serialize complete GraphQL request");
    return String();
  }
  return body;
}

#ifdef SIMULATOR
HardcoverClient::Error postGraphql(const char* query, String& responseBody) {
  HardcoverClient::lastHttpCode = 0;
  HardcoverClient::lastTransportError = 0;
  setLastErrorDetail("");
  if (!HARDCOVER_STORE.hasApiToken()) return HardcoverClient::NO_TOKEN;
  if (WiFi.status() != WL_CONNECTED) {
    setLastErrorDetail("WiFi not connected");
    return HardcoverClient::NETWORK_ERROR;
  }

  HTTPClient http;
  WiFiClientSecure secureClient;
  secureClient.setInsecure();
  http.begin(secureClient, API_URL);
  http.addHeader("Content-Type", "application/json");
  http.addHeader("Accept", "application/json");
  http.addHeader("User-Agent", "CrossCover-X4-Hardcover");
  http.addHeader("Authorization", HARDCOVER_STORE.getApiToken().c_str());

  String body = makeBody(query);
  const int httpCode = http.POST(body);
  HardcoverClient::lastHttpCode = httpCode;
  HardcoverClient::lastTransportError = httpCode < 0 ? httpCode : 0;
  responseBody = http.getString();
  http.end();
  if (responseBody.length() > 16384) {
    responseBody = String();
    return HardcoverClient::RESPONSE_TOO_LARGE;
  }

  if (httpCode == 200) return HardcoverClient::OK;
  if (httpCode == 401 || httpCode == 403) {
    setLastErrorDetail("Token expired or invalid");
    return HardcoverClient::AUTH_FAILED;
  }
  if (httpCode == 429) {
    setLastErrorDetail("Rate limited");
    return HardcoverClient::RATE_LIMITED;
  }
  if (httpCode < 0) {
    setLastErrorDetail("HTTP request failed", httpCode, HardcoverClient::lastTransportError);
    return HardcoverClient::NETWORK_ERROR;
  }
  return HardcoverClient::SERVER_ERROR;
}
#else
HardcoverClient::Error postGraphql(const char* query, String& responseBody) {
  HardcoverClient::lastHttpCode = 0;
  HardcoverClient::lastTransportError = 0;
  setLastErrorDetail("");
  if (!HARDCOVER_STORE.hasApiToken()) return HardcoverClient::NO_TOKEN;
  if (WiFi.status() != WL_CONNECTED) {
    LOG_ERR("HDC", "WiFi is not connected before Hardcover request (status=%d)", static_cast<int>(WiFi.status()));
    setLastErrorDetail("WiFi not connected");
    return HardcoverClient::NETWORK_ERROR;
  }
  if (!halClock.ensureSystemTimeForTls()) {
    setLastErrorDetail("System time sync failed");
    return HardcoverClient::TIME_ERROR;
  }
  const uint32_t freeHeap = ESP.getFreeHeap();
  const uint32_t maxAllocHeap = ESP.getMaxAllocHeap();
  // An established session already owns its handshake allocations. Applying
  // the cold-handshake threshold again would reject its second request.
  if (!sessionHttp && (freeHeap < MIN_HEAP_FOR_TLS || maxAllocHeap < MIN_MAX_ALLOC_FOR_TLS)) {
    LOG_ERR("HDC", "Insufficient heap for TLS: free=%u maxAlloc=%u needFree=%u needMaxAlloc=%u",
            static_cast<unsigned>(freeHeap), static_cast<unsigned>(maxAllocHeap),
            static_cast<unsigned>(MIN_HEAP_FOR_TLS), static_cast<unsigned>(MIN_MAX_ALLOC_FOR_TLS));
    setLastErrorDetail("Not enough contiguous memory for secure connection");
    return HardcoverClient::LOW_MEMORY;
  }
  String body = makeBody(query);
  if (body.isEmpty()) return HardcoverClient::LOW_MEMORY;
  if (!sessionHttp) {
    // Allocate the client once per foreground session; it owns the socket and
    // is freed by shutdownNetwork(), including when Wi-Fi is already off.
    sessionHttp = makeUniqueNoThrow<freeink::SecureHttpClient>();
    if (!sessionHttp) {
      LOG_ERR("HDC", "Could not allocate HTTPS session");
      return HardcoverClient::LOW_MEMORY;
    }
  }
  auto& http = *sessionHttp;
  http.setTimeout(15000);
  http.setCACert(HardcoverTls::ROOT_CA);
  if (!http.begin(API_URL)) {
    LOG_ERR("HDC", "Invalid Hardcover API URL");
    setLastErrorDetail("HTTP init failed");
    return HardcoverClient::NETWORK_ERROR;
  }
  http.addHeader("Content-Type", "application/json");
  http.addHeader("Accept", "application/json");
  http.setUserAgent("CrossCover-X4-Hardcover");
  http.addHeader("Authorization", HARDCOVER_STORE.getApiToken());

  LOG_INF("HDC", "POST Hardcover GraphQL bytes=%u heap=%u maxAlloc=%u", static_cast<unsigned>(body.length()),
          static_cast<unsigned>(freeHeap), static_cast<unsigned>(maxAllocHeap));
  const size_t maximum = std::strncmp(query, "mutation", 8) == 0 ? 2048 : std::strstr(query, "GetMe") ? 1024 : 16384;
  responseBody = String();
  bool tooLarge = false;
  bool allocationFailed = false;
  const int httpCode = http.sendRequest("POST", reinterpret_cast<const uint8_t*>(body.c_str()), body.length(),
                                        [&](const uint8_t* bytes, size_t count) {
                                          if (count > maximum - responseBody.length()) {
                                            tooLarge = true;
                                            return false;
                                          }
                                          if (!responseBody.concat(reinterpret_cast<const char*>(bytes), count)) {
                                            allocationFailed = true;
                                            return false;
                                          }
                                          return true;
                                        });
  HardcoverClient::lastHttpCode = httpCode;
  HardcoverClient::lastTransportError = httpCode < 0 ? httpCode : 0;
  const bool complete = http.responseComplete();
  if (tooLarge || allocationFailed || !complete) {
    http.end();
    sessionHttp.reset();
    responseBody = String();
    setLastErrorDetail(tooLarge ? "Response exceeds device limit" : "Incomplete API response");
    return tooLarge           ? HardcoverClient::RESPONSE_TOO_LARGE
           : allocationFailed ? HardcoverClient::LOW_MEMORY
           : httpCode < 0     ? HardcoverClient::TLS_ERROR
                              : HardcoverClient::NETWORK_ERROR;
  }

  LOG_INF("HDC", "Hardcover response http=%d bytes=%u", httpCode, static_cast<unsigned>(responseBody.length()));
  if (httpCode == 200 && responseBody.isEmpty()) {
    setLastErrorDetail("Empty API response");
    return HardcoverClient::SERVER_ERROR;
  }
  if (httpCode == 200) return HardcoverClient::OK;
  if (httpCode == 401 || httpCode == 403) {
    setLastErrorDetail(httpCode == 401 ? "Token expired or invalid" : "Token is missing required permissions");
    return HardcoverClient::AUTH_FAILED;
  }
  if (httpCode == 429) {
    setLastErrorDetail("Rate limited");
    return HardcoverClient::RATE_LIMITED;
  }
  if (httpCode < 0) {
    LOG_ERR("HDC", "SecureHttpClient TLS/transport connection failed");
    setLastErrorDetail("TLS connection failed");
    return HardcoverClient::TLS_ERROR;
  }
  setLastErrorDetail("HTTP server error", httpCode, 0);
  return HardcoverClient::SERVER_ERROR;
}
#endif
}  // namespace

HardcoverClient::Error HardcoverClient::authenticate() {
  String body;
  const Error requestError = postGraphql("query GetMe { me { id username } }", body);
  Error result = requestError == OK ? parseAuth(body.c_str()) : requestError;
  if (result == AUTH_FAILED) {
    // Do not let a failed replacement token continue using the previous
    // account for later private user_books requests.
    HARDCOVER_STORE.setUserInfo(0, "");
    if (!HARDCOVER_STORE.saveToFile()) {
      LOG_ERR("HDC", "Failed to clear cached Hardcover identity after auth failure");
    }
  }
  return result;
}

HardcoverClient::Error findUserBookRecord(const int bookId, UserBookRecord& outRecord, const bool force = false) {
  const int userId = HARDCOVER_STORE.getUserId();
  if (userId <= 0) {
    setLastErrorDetail("Authenticate Hardcover first");
    return HardcoverClient::AUTH_FAILED;
  }
  if (!force && sessionBookId == bookId && sessionUserId == userId) {
    outRecord = sessionRecord;
    return HardcoverClient::OK;
  }

  char query[320];
  snprintf(
      query, sizeof(query),
      "query { user_books(where: {user_id: {_eq: %d}, book_id: {_eq: %d}}, limit: 1) { id status_id edition_id book { "
      "pages } user_book_reads(order_by: {started_at: desc}, limit: 1) { id edition_id edition { pages } } } }",
      userId, bookId);
  String body;
  const HardcoverClient::Error err = postGraphql(query, body);
  const auto result = err == HardcoverClient::OK ? parseUserBookRecord(body.c_str(), outRecord) : err;
  if (result == HardcoverClient::OK) {
    sessionRecord = outRecord;
    sessionBookId = bookId;
    sessionUserId = userId;
  } else
    sessionBookId = 0;
  return result;
}

HardcoverClient::Error HardcoverClient::upsertBookStatus(int bookId, int statusId) {
  if (bookId <= 0 || statusId < 1 || statusId > 5) {
    setLastErrorDetail("Invalid book or reading status");
    return API_ERROR;
  }
  UserBookRecord userBook;
  Error err = findUserBookRecord(bookId, userBook);
  if (err != OK) return err;

  char query[256];
  if (userBook.id > 0) {
    snprintf(query, sizeof(query), "mutation { update_user_book(id: %d, object: {status_id: %d}) { id } }", userBook.id,
             statusId);
  } else {
    snprintf(query, sizeof(query), "mutation { insert_user_book(object: {book_id: %d, status_id: %d}) { id } }", bookId,
             statusId);
  }
  String body;
  err = postGraphql(query, body);
  err = err == OK ? parseOk(body.c_str()) : err;
  if (err == OK && userBook.id > 0)
    sessionRecord.statusId = statusId;
  else
    sessionBookId = 0;
  return err;
}

HardcoverClient::Error HardcoverClient::updateProgress(int bookId, int progressPercent, int editionId,
                                                       int editionPages) {
  if (bookId <= 0) {
    setLastErrorDetail("Invalid book");
    return API_ERROR;
  }
  UserBookRecord userBook;
  Error err = findUserBookRecord(bookId, userBook);
  if (err != OK) return err;
  if (userBook.id <= 0) {
    err = upsertBookStatus(bookId, 2);
    if (err != OK) return err;
    err = findUserBookRecord(bookId, userBook);
    if (err != OK) return err;
  }
  if (userBook.id <= 0) {
    setLastErrorDetail("Book is not in library");
    return API_ERROR;
  }

  if (progressPercent < 0) progressPercent = 0;
  if (progressPercent > 100) progressPercent = 100;
  const int pages = editionPages > 0                                     ? editionPages
                    : (editionId > 0 && editionId != userBook.editionId) ? 0
                                                                         : userBook.pages;
  if (pages <= 0) {
    LOG_ERR("HDC", "Cannot convert progress to pages: Hardcover edition has no page count");
    setLastErrorDetail("Hardcover edition has no page count; progress was not changed");
    return API_ERROR;
  }
  const int progressPages = static_cast<int>((int64_t(pages) * progressPercent + 50) / 100);

  char query[320];
  if (userBook.readId > 0) {
    if (editionId > 0) {
      snprintf(query, sizeof(query),
               "mutation { update_user_book_read(id: %d, object: {progress_pages: %d, edition_id: %d}) { id } }",
               userBook.readId, progressPages, editionId);
    } else {
      snprintf(query, sizeof(query), "mutation { update_user_book_read(id: %d, object: {progress_pages: %d}) { id } }",
               userBook.readId, progressPages);
    }
  } else if (editionId > 0) {
    snprintf(query, sizeof(query),
             "mutation { insert_user_book_read(user_book_id: %d, user_book_read: {progress_pages: %d, edition_id: %d}) "
             "{ id } }",
             userBook.id, progressPages, editionId);
  } else if (userBook.editionId > 0) {
    snprintf(query, sizeof(query),
             "mutation { insert_user_book_read(user_book_id: %d, user_book_read: {progress_pages: %d, edition_id: %d}) "
             "{ id } }",
             userBook.id, progressPages, userBook.editionId);
  } else {
    snprintf(query, sizeof(query),
             "mutation { insert_user_book_read(user_book_id: %d, user_book_read: {progress_pages: %d}) { id } }",
             userBook.id, progressPages);
  }
  String body;
  err = postGraphql(query, body);
  err = err == OK ? parseOk(body.c_str()) : err;
  if (err != OK || userBook.readId <= 0)
    sessionBookId = 0;
  else if (editionId > 0) {
    sessionRecord.editionId = editionId;
    sessionRecord.pages = pages;
  }
  return err;
}

HardcoverClient::Error HardcoverClient::rateBook(int bookId, float rating, int statusId) {
  if (bookId <= 0 || !(rating >= 0.5f && rating <= 5.0f) || static_cast<int>(rating * 2) != rating * 2) {
    setLastErrorDetail("Rating must be 0.5 to 5 stars in half-star steps");
    return API_ERROR;
  }
  UserBookRecord userBook;
  Error err = findUserBookRecord(bookId, userBook);
  if (err != OK) return err;

  const int preservedStatus = userBook.id > 0 ? userBook.statusId : statusId;
  const int desiredStatus = preservedStatus >= 1 && preservedStatus <= 5 ? preservedStatus : 1;
  char query[256];
  if (userBook.id > 0) {
    snprintf(query, sizeof(query),
             "mutation { update_user_book(id: %d, object: {rating: %.1f, status_id: %d}) { id } }", userBook.id,
             static_cast<double>(rating), desiredStatus);
  } else {
    snprintf(query, sizeof(query),
             "mutation { insert_user_book(object: {book_id: %d, status_id: %d, rating: %.1f}) { id } }", bookId,
             desiredStatus, static_cast<double>(rating));
  }
  String body;
  err = postGraphql(query, body);
  if (err != OK) return err;
  err = parseOk(body.c_str());
  if (err != OK) return err;
  // Verify server-side rating rules did not also change the reading status.
  body = String();
  UserBookRecord updated;
  err = findUserBookRecord(bookId, updated, true);
  if (err != OK) return err;
  if (updated.id <= 0) {
    setLastErrorDetail("Rated book could not be verified");
    LOG_ERR("HDC", "Rated book missing from verification response");
    return API_ERROR;
  }
  return updated.statusId == desiredStatus ? OK : upsertBookStatus(bookId, desiredStatus);
}

HardcoverClient::Error HardcoverClient::fetchLibrary(std::vector<HardcoverLibraryBook>& outBooks, int limit, int bookId,
                                                     int offset) {
  const int userId = HARDCOVER_STORE.getUserId();
  if (userId <= 0) {
    setLastErrorDetail("Authenticate Hardcover first");
    return AUTH_FAILED;
  }

  char bookFilter[48] = "";
  if (bookId > 0) snprintf(bookFilter, sizeof(bookFilter), ", book_id: {_eq: %d}", bookId);
  // Bounded query buffer replaces the previous 768-byte frame.
  char query[384];
  const int queryBytes = snprintf(
      query, sizeof(query),
      "query { user_books(where: {user_id: {_eq: %d}%s}, limit: %d, offset: %d, order_by: [{date_added: desc}, "
      "{id: desc}]) { id status_id "
      "rating user_book_reads(order_by: {started_at: desc}, limit: 1) { id progress_pages edition_id edition { pages "
      "} } book { id title pages } "
      "} }",
      userId, bookFilter, std::clamp(limit, 1, 20), std::max(0, offset));
  if (queryBytes < 0 || static_cast<size_t>(queryBytes) >= sizeof(query)) {
    LOG_ERR("HDC", "Library query exceeds bounded buffer");
    return API_ERROR;
  }
  String body;
  Error err = postGraphql(query, body);
  err = err == OK ? parseLibrary(body.c_str(), outBooks) : err;
  if (err == OK && bookId > 0) {
    sessionRecord = {};
    if (!outBooks.empty()) {
      const auto& book = outBooks.front();
      sessionRecord = {book.userBookId, book.editionId, book.pages, book.readId, book.statusId};
    }
    // Old fixtures/custom servers without the requested ID must be resolved
    // with a normal lookup rather than treated as a missing library entry.
    sessionBookId = outBooks.empty() || sessionRecord.id > 0 ? bookId : 0;
    sessionUserId = userId;
  }
  return err;
}

HardcoverClient::Error HardcoverClient::getBookDetails(int bookId, HardcoverBookSearchResult& outBook) {
  outBook = {};
  if (bookId <= 0) {
    setLastErrorDetail("Invalid book ID");
    LOG_ERR("HDC", "Invalid book ID for metadata lookup");
    return API_ERROR;
  }
  // Bounded metadata query, used only during linking or opening book details.
  char query[256];
  snprintf(query, sizeof(query),
           "query { books(where: {id: {_eq: %d}}, limit: 1) { id title pages contributions(limit: 1) { author { name } "
           "} default_ebook_edition { id pages } default_physical_edition { id pages } } }",
           bookId);
  String body;
  const auto error = postGraphql(query, body);
  if (error != OK) return error;
  JsonDocument doc;
  if (deserializeJson(doc, body)) {
    setLastErrorDetail("Invalid book metadata response");
    LOG_ERR("HDC", "Could not parse book metadata response");
    return JSON_ERROR;
  }
  if (hasGraphqlErrors(doc)) {
    setGraphqlErrorDetail(doc, "Book details error");
    return API_ERROR;
  }
  const JsonObjectConst book = doc["data"]["books"][0];
  outBook.bookId = book["id"] | 0;
  outBook.title = book["title"] | std::string{};
  outBook.author = book["contributions"][0]["author"]["name"] | std::string{};
  JsonObjectConst edition = book["default_ebook_edition"];
  if (edition.isNull() || (edition["pages"] | 0) <= 0) edition = book["default_physical_edition"];
  outBook.editionId = edition["id"] | 0;
  outBook.pages = edition["pages"] | 0;
  if (outBook.bookId <= 0) {
    setLastErrorDetail("Book not found");
    return API_ERROR;
  }
  return OK;
}

HardcoverClient::Error HardcoverClient::searchBook(const std::string& searchQuery, HardcoverBookSearchResult& outBook) {
  if (searchQuery.empty()) {
    setLastErrorDetail("Missing search text");
    return API_ERROR;
  }

  // ISBN identifies an edition, so resolve it directly instead of attaching
  // progress to Hardcover's unrelated default book edition.
  char normalizedIsbn[14];
  if (HardcoverIsbn::normalize(searchQuery, normalizedIsbn)) {
    char editionQuery[320];
    const char* field = strlen(normalizedIsbn) == 10 ? "isbn_10" : "isbn_13";
    int pos = snprintf(editionQuery, sizeof(editionQuery), "query { editions(where: {%s: {_eq: ", field);
    if (pos <= 0 || static_cast<size_t>(pos) >= sizeof(editionQuery)) return LOW_MEMORY;
    size_t queryPos = static_cast<size_t>(pos);
    if (!appendGraphqlStringLiteral(editionQuery, sizeof(editionQuery), queryPos, normalizedIsbn)) return LOW_MEMORY;
    const int suffix = snprintf(editionQuery + queryPos, sizeof(editionQuery) - queryPos,
                                "}}, limit: 1) { id pages title book { id title } } }");
    if (suffix <= 0 || static_cast<size_t>(suffix) >= sizeof(editionQuery) - queryPos) return LOW_MEMORY;
    String editionBody;
    const Error requestError = postGraphql(editionQuery, editionBody);
    if (requestError != OK) return requestError;
    JsonDocument editionDoc;
    const DeserializationError editionJsonError = deserializeJson(editionDoc, editionBody.c_str());
    if (editionJsonError) {
      setLastErrorDetail("Invalid ISBN lookup response");
      return JSON_ERROR;
    }
    if (hasGraphqlErrors(editionDoc)) {
      setGraphqlErrorDetail(editionDoc, "ISBN lookup failed");
      return API_ERROR;
    }
    JsonObjectConst edition = editionDoc["data"]["editions"][0].as<JsonObjectConst>();
    if (edition.isNull()) {
      setLastErrorDetail("No edition matched that ISBN");
      return API_ERROR;
    }
    outBook.editionId = edition["id"] | 0;
    outBook.pages = edition["pages"] | 0;
    outBook.bookId = edition["book"]["id"] | 0;
    outBook.title = edition["book"]["title"] | edition["title"] | std::string("");
    if (outBook.bookId <= 0 || outBook.editionId <= 0) {
      setLastErrorDetail("ISBN lookup did not identify a book edition");
      return API_ERROR;
    }
    return OK;
  }

  char query[384];
  size_t pos = 0;
  const int prefixLen = snprintf(query, sizeof(query), "query { search(query: ");
  if (prefixLen <= 0 || static_cast<size_t>(prefixLen) >= sizeof(query)) return LOW_MEMORY;
  pos = static_cast<size_t>(prefixLen);
  if (!appendGraphqlStringLiteral(query, sizeof(query), pos, searchQuery.c_str())) return LOW_MEMORY;
  const int suffixLen =
      snprintf(query + pos, sizeof(query) - pos, ", query_type: \"Book\", per_page: 5, page: 1) { ids } }");
  if (suffixLen <= 0 || static_cast<size_t>(suffixLen) >= sizeof(query) - pos) return LOW_MEMORY;

  String body;
  Error err = postGraphql(query, body);
  return err == OK ? parseBookSearch(body.c_str(), "", outBook) : err;
}

HardcoverClient::Error HardcoverClient::searchBook(const std::string& title, const std::string& author,
                                                   HardcoverBookSearchResult& outBook) {
  std::vector<HardcoverBookSearchResult> books;
  const Error err = searchBooks(title, author, books, 1);
  if (err != OK) return err;
  outBook = books[0];
  return OK;
}

HardcoverClient::Error HardcoverClient::searchBooks(const std::string& title, const std::string& author,
                                                    std::vector<HardcoverBookSearchResult>& outBooks, const int limit) {
  outBooks.clear();
  outBooks.reserve(static_cast<size_t>(std::max(1, std::min(limit, 5))));
  char searchText[192];
  snprintf(searchText, sizeof(searchText), "%s%s%s", title.c_str(), author.empty() ? "" : " ", author.c_str());
  if (title.empty()) {
    HardcoverBookSearchResult book;
    const Error err = searchBook(searchText, book);
    if (err == OK) outBooks.push_back(book);
    return err;
  }

  char query[384];
  size_t pos = 0;
  const int prefixLen = snprintf(query, sizeof(query), "query { search(query: ");
  if (prefixLen <= 0 || static_cast<size_t>(prefixLen) >= sizeof(query)) return LOW_MEMORY;
  pos = static_cast<size_t>(prefixLen);
  if (!appendGraphqlStringLiteral(query, sizeof(query), pos, searchText)) return LOW_MEMORY;
  const int suffixLen =
      snprintf(query + pos, sizeof(query) - pos, ", query_type: \"Book\", per_page: 5, page: 1) { ids } }");
  if (suffixLen <= 0 || static_cast<size_t>(suffixLen) >= sizeof(query) - pos) return LOW_MEMORY;

  String body;
  Error err = postGraphql(query, body);
  return err == OK ? parseBookSearch(body.c_str(), "", outBooks, limit) : err;
}

void HardcoverClient::shutdownNetwork() {
  sessionBookId = 0;
  sessionUserId = 0;
#ifndef SIMULATOR
  sessionHttp.reset();
#endif
  const uint32_t freeBefore = ESP.getFreeHeap();
  const uint32_t maxBefore = ESP.getMaxAllocHeap();
  if (WiFi.getMode() == WIFI_OFF) return;

  LOG_INF("HDC", "Shutting down Wi-Fi after Hardcover session: mode=%d free=%u maxAlloc=%u",
          static_cast<int>(WiFi.getMode()), static_cast<unsigned>(freeBefore), static_cast<unsigned>(maxBefore));
  WiFi.disconnect(false);
  delay(30);
  WiFi.mode(WIFI_OFF);
  LOG_INF("HDC", "Hardcover Wi-Fi shutdown complete: free=%u maxAlloc=%u", static_cast<unsigned>(ESP.getFreeHeap()),
          static_cast<unsigned>(ESP.getMaxAllocHeap()));
}

const char* HardcoverClient::errorString(Error error) {
  switch (error) {
    case OK:
      return "OK";
    case NO_TOKEN:
      return "No API token";
    case LOW_MEMORY:
      return "Low memory";
    case NETWORK_ERROR:
      return "Network error";
    case AUTH_FAILED:
      return "Auth failed";
    case RATE_LIMITED:
      return "Rate limited";
    case SERVER_ERROR:
      return "Server error";
    case JSON_ERROR:
      return "JSON error";
    case API_ERROR:
      return "API error";
    case TIME_ERROR:
      return "System clock unavailable";
    case TLS_ERROR:
      return "Secure connection failed";
    case RESPONSE_TOO_LARGE:
      return "Response exceeds device limit";
    case STORAGE_ERROR:
      return "SD storage error";
  }
  return "Unknown error";
}

const char* HardcoverClient::lastErrorDetail() { return lastErrorDetailBuffer; }
