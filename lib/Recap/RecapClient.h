#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
class Epub;
namespace Recap {
// Persists a local handoff only. Upload starts after consent and reader shutdown.
bool prepare(Epub& epub, int currentSpine);
enum class PrepareError { None, NoCompletedChapter, Unsupported, SaveFailed, LowMemory };
PrepareError prepareError();
bool hasRequest();
std::string scopeTitle();
std::string bookTitle();
bool loadCached(std::string& summary, uint32_t* generatedAt = nullptr, bool allowPrevious = false);
bool hasPendingRefresh();
bool requestRefresh();
using Progress = void (*)(void* context, size_t done, size_t total);
using Abort = bool (*)(void* context);
std::string generate(Progress progress = nullptr, void* context = nullptr, uint32_t* retryAfter = nullptr,
                     Abort abort = nullptr, bool* generationSubmitted = nullptr);
}  // namespace Recap
