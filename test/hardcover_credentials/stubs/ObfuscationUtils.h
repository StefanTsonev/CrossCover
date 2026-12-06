#pragma once
#include <cstdint>
#include <string>
// Storage/identity tests only; production MAC-based obfuscation is not replaced.
namespace obfuscation {
enum class DecodeStatus : uint8_t { EMPTY, INVALID, TOO_LONG, LEGACY, VALIDATED };
inline std::string obfuscateToBase64(const std::string& value) { return value; }
inline std::string deobfuscateFromBase64(const char* value, DecodeStatus* status) {
  *status = DecodeStatus::VALIDATED;
  return value;
}
}  // namespace obfuscation
