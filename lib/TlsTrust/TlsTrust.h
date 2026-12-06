#pragma once
#include <cstddef>

// Small public trust set for the integrations' HTTPS endpoints. Kept in flash;
// Hardcover uses its one anchor, public mirrors use the bounded common set.
namespace TlsTrust {
extern const char ISRG_X1[];
extern const char GLOBALSIGN[];
extern const char* const PUBLIC_ROOTS[];
extern const size_t PUBLIC_ROOT_COUNT;
}  // namespace TlsTrust
