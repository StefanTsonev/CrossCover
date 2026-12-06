#pragma once

#include <cstddef>
#include <string_view>

namespace HardcoverIsbn {
// Caller owns fourteen bytes: thirteen ISBN characters and a terminator.
inline bool normalize(std::string_view input, char (&out)[14]) {
  size_t length = 0;
  for (char c : input) {
    if (c == ' ' || c == '-') continue;
    if (length == 13 || !((c >= '0' && c <= '9') || c == 'X' || c == 'x')) return false;
    out[length++] = c == 'x' ? 'X' : c;
  }
  out[length] = '\0';
  if (length != 10 && length != 13) return false;
  int sum = 0;
  for (size_t i = 0; i < length; ++i) {
    if (out[i] == 'X' && (length != 10 || i != 9)) return false;
    const int digit = out[i] == 'X' ? 10 : out[i] - '0';
    sum += digit * (length == 10 ? 10 - static_cast<int>(i) : i % 2 ? 3 : 1);
  }
  return sum % (length == 10 ? 11 : 10) == 0;
}
inline bool valid(std::string_view input) {
  char value[14];
  return normalize(input, value);
}
}  // namespace HardcoverIsbn
