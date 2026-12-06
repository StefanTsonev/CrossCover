#include "HardcoverCredentialStore.h"

#include <ArduinoJson.h>
#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>
#include <ObfuscationUtils.h>
#include <PersistableStore.h>

#include <cstring>
#include <utility>

HardcoverCredentialStore HardcoverCredentialStore::instance;

namespace {
constexpr char HARDCOVER_FILE_JSON[] = "/.crosspoint/hardcover.json";
constexpr char HARDCOVER_TOKEN_TXT[] = "/.crosspoint/hardcover_token.txt";
constexpr size_t HARDCOVER_TOKEN_BUFFER_SIZE = 2048;

char* trimTokenInPlace(char* raw) {
  if (!raw) return nullptr;

  char* start = raw;
  while (*start == ' ' || *start == '\t' || *start == '\r' || *start == '\n') {
    start++;
  }

  char* end = start + strlen(start);
  while (end > start && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r' || end[-1] == '\n')) {
    end--;
  }
  *end = '\0';
  return start;
}

std::string trimToken(char* raw) { return raw ? trimTokenInPlace(raw) : ""; }

bool startsWithBearer(const std::string& token) {
  constexpr char prefix[] = "Bearer ";
  if (token.size() < sizeof(prefix) - 1) return false;
  for (size_t i = 0; i < sizeof(prefix) - 1; i++) {
    char c = token[i];
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    char expected = prefix[i];
    if (expected >= 'A' && expected <= 'Z') expected = static_cast<char>(expected - 'A' + 'a');
    if (c != expected) return false;
  }
  return true;
}

std::string stripTokenWrapper(std::string token) {
  if (token.rfind("authorization", 0) == 0 || token.rfind("Authorization", 0) == 0) {
    const size_t equalsPos = token.find('=');
    if (equalsPos != std::string::npos) {
      token = token.substr(equalsPos + 1);
    }
  }

  char* scratch = token.empty() ? nullptr : token.data();
  token = trimToken(scratch);
  if (token.size() >= 2 &&
      ((token.front() == '"' && token.back() == '"') || (token.front() == '\'' && token.back() == '\''))) {
    token = token.substr(1, token.size() - 2);
  }
  scratch = token.empty() ? nullptr : token.data();
  return trimToken(scratch);
}

std::string normalizeToken(const std::string& token) {
  std::string normalized = stripTokenWrapper(token);
  if (normalized.empty() || startsWithBearer(normalized)) return normalized;
  return std::string("Bearer ") + normalized;
}
}  // namespace

bool HardcoverCredentialStore::saveToFile() const {
  JsonDocument doc;
  doc["apiToken_obf"] = obfuscation::obfuscateToBase64(apiToken);
  doc["userId"] = userId;
  doc["username"] = username;

  return PersistableStoreBase::writeDocToFileAtomically(HARDCOVER_FILE_JSON, doc);
}

bool HardcoverCredentialStore::loadFromFile() {
  const std::string backupPath = std::string(HARDCOVER_FILE_JSON) + ".bak";
  if (!Storage.exists(HARDCOVER_FILE_JSON) && !Storage.exists(backupPath.c_str())) {
    LOG_DBG("HDC", "No Hardcover credentials file found");
    return false;
  }

  JsonDocument doc;
  if (!PersistableStoreBase::readDocFromFile(HARDCOVER_FILE_JSON, doc)) return false;

  obfuscation::DecodeStatus status = obfuscation::DecodeStatus::INVALID;
  std::string loadedToken = obfuscation::deobfuscateFromBase64(doc["apiToken_obf"] | "", &status);
  const bool legacyToken =
      status == obfuscation::DecodeStatus::INVALID || status == obfuscation::DecodeStatus::EMPTY || loadedToken.empty();
  if (legacyToken) {
    loadedToken = doc["apiToken"] | std::string("");
  }
  loadedToken = normalizeToken(loadedToken);
  const int loadedUserId = doc["userId"] | 0;
  const std::string loadedUsername = doc["username"] | std::string("");

  apiToken = loadedToken;
  userId = loadedUserId;
  username = loadedUsername;
  if (legacyToken && !apiToken.empty() && !saveToFile()) {
    LOG_ERR("HDC", "Could not migrate legacy Hardcover credentials");
  }
  return true;
}

bool HardcoverCredentialStore::importTokenFile() {
  importError = ImportError::None;
  if (!Storage.exists(HARDCOVER_TOKEN_TXT)) {
    importError = ImportError::Missing;
    return false;
  }

  auto token = makeUniqueNoThrow<char[]>(HARDCOVER_TOKEN_BUFFER_SIZE);
  if (!token) {
    LOG_ERR("HDC", "Could not allocate Hardcover token import buffer");
    importError = ImportError::LowMemory;
    return false;
  }

  const size_t bytesRead = Storage.readFileToBuffer(HARDCOVER_TOKEN_TXT, token.get(), HARDCOVER_TOKEN_BUFFER_SIZE,
                                                    HARDCOVER_TOKEN_BUFFER_SIZE - 1);
  if (bytesRead == 0) {
    importError = ImportError::Invalid;
    return false;
  }
  if (bytesRead >= HARDCOVER_TOKEN_BUFFER_SIZE - 1) {
    LOG_ERR("HDC", "Hardcover token file is too large or was truncated");
    importError = ImportError::TooLarge;
    return false;
  }

  std::string trimmed = normalizeToken(trimToken(token.get()));
  if (trimmed.empty() || trimmed.size() > 1024) {
    importError = ImportError::Invalid;
    return false;
  }
  // Use the same transactional identity reset as the web portal. A failed
  // write must not leave the replacement key paired with the previous user.
  if (!saveApiToken(trimmed)) {
    importError = ImportError::SaveFailed;
    return false;
  }
  if (!Storage.remove(HARDCOVER_TOKEN_TXT)) {
    LOG_ERR("HDC", "Key saved, but plaintext import file could not be removed");
    importError = ImportError::SourceRetained;
  }
  return true;
}

void HardcoverCredentialStore::setApiToken(const std::string& token) { apiToken = normalizeToken(token); }

bool HardcoverCredentialStore::saveApiToken(const std::string& token) {
  const std::string normalized = normalizeToken(token);
  if (normalized.empty() || normalized.size() > 1024) return false;
  if (normalized == apiToken) return true;
  const std::string previousToken = apiToken;
  const int previousUserId = userId;
  const std::string previousUsername = username;
  apiToken = normalized;
  userId = 0;
  username.clear();
  if (saveToFile()) return true;
  apiToken = previousToken;
  userId = previousUserId;
  username = previousUsername;
  return false;
}

bool HardcoverCredentialStore::clearApiToken() {
  const std::string previousToken = apiToken;
  const int previousUserId = userId;
  const std::string previousUsername = username;
  apiToken.clear();
  userId = 0;
  username.clear();
  if (!saveToFile()) {
    apiToken = previousToken;
    userId = previousUserId;
    username = previousUsername;
    LOG_ERR("HDC", "Could not persist cleared Hardcover credentials");
    return false;
  }
  if (Storage.exists(HARDCOVER_TOKEN_TXT) && !Storage.remove(HARDCOVER_TOKEN_TXT)) {
    LOG_ERR("HDC", "Credentials cleared, but plaintext import file could not be removed");
    return false;
  }
  return true;
}

void HardcoverCredentialStore::setUserInfo(int id, const std::string& name) {
  userId = id;
  username = name;
}
