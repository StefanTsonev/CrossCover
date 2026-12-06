#pragma once

#include <climits>
#include <cstddef>
#include <cstring>

// Shared with native tests; deliberately independent of the network/ESP SDK.
namespace CrossCoverRelease {
struct Version {
  int base[4] = {};
  int revision = 0;
  int channel = 2;  // dev < rc < release
  int candidate = 0;
  bool valid = false;
};

inline bool number(const char*& p, int& value) {
  if (*p < '0' || *p > '9') return false;
  value = 0;
  while (*p >= '0' && *p <= '9') {
    const int digit = *p++ - '0';
    if (value > (INT_MAX - digit) / 10) return false;
    value = value * 10 + digit;
  }
  return true;
}

inline Version parse(const char* text) {
  Version v;
  if (!text) return v;
  const char* p = text;
  if (*p == 'v' || *p == 'V') ++p;
  int count = 0;
  do {
    if (count == 4 || !number(p, v.base[count++])) return v;
    if (*p != '.') break;
    ++p;
  } while (true);
  constexpr char fork[] = "-crosscover.";
  if (count < 3 || std::strncmp(p, fork, sizeof(fork) - 1) != 0) return v;
  p += sizeof(fork) - 1;
  if (!number(p, v.revision) || v.revision < 1) return v;
  if (std::strncmp(p, "-rc", 3) == 0) {
    v.channel = 1;
    p += 3;
    if (*p == '.') ++p;
    if (!number(p, v.candidate)) return v;
  } else if (std::strcmp(p, "-dev") == 0) {
    v.channel = 0;
    p += 4;
  }
  v.valid = *p == '\0';
  return v;
}

inline int compare(const char* latest, const char* current) {
  const Version a = parse(latest), b = parse(current);
  if (!a.valid || !b.valid) return 0;
  for (size_t i = 0; i < 4; ++i) {
    if (a.base[i] != b.base[i]) return a.base[i] > b.base[i] ? 1 : -1;
  }
  if (a.revision != b.revision) return a.revision > b.revision ? 1 : -1;
  if (a.channel != b.channel) return a.channel > b.channel ? 1 : -1;
  if (a.candidate != b.candidate) return a.candidate > b.candidate ? 1 : -1;
  return 0;
}

inline bool assetBelongsToRelease(const char* url, const char* tag) {
  constexpr char prefix[] = "https://github.com/StefanTsonev/CrossCover/releases/download/";
  if (!url || !parse(tag).valid || std::strncmp(url, prefix, sizeof(prefix) - 1) != 0) return false;
  const char* path = url + sizeof(prefix) - 1;
  const size_t length = std::strlen(tag);
  return std::strncmp(path, tag, length) == 0 && path[length] == '/' && path[length + 1] != '\0';
}
}  // namespace CrossCoverRelease
