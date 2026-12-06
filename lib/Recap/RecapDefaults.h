#pragma once
#include <TlsTrust.h>

// Public service defaults. These constants reside in flash; no API secret is
// embedded. Keep the verified CA available before the first network request.
namespace RecapDefaults {
static constexpr char URL[] = "https://crosscover-recap.crosscover-annas.workers.dev";
// Keep in step with recap-worker core.VERSION and the configured model.
static constexpr char CACHE_VERSION[] = "epub-prefix-v3|gemini-3.5-flash-lite";
// Shared public anchor; no per-feature certificate copy.
static constexpr const char* ROOT_CA = TlsTrust::GLOBALSIGN;
}  // namespace RecapDefaults
