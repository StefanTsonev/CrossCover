#pragma once

#include <ArduinoJson.h>

#include <string>

// Per-book records. The legacy array is read one bounded object at a time and
// retained as a recovery source; an atomic per-book record takes precedence.
namespace HardcoverLinkStorage {
using Visitor = bool (*)(void*, JsonDocument&);
bool load(const std::string& path, JsonDocument& doc);
bool save(JsonDocument& doc);
bool visit(void* context, Visitor visitor);
}  // namespace HardcoverLinkStorage
