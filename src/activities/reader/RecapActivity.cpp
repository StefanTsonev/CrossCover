#include "RecapActivity.h"

#include <GfxRenderer.h>
#include <Memory.h>
#include <RecapClient.h>
#include <WiFi.h>

#include <algorithm>
#include <ctime>

#include "MappedInputManager.h"
#include "SilentRestart.h"
#include "activities/network/WifiSelectionActivity.h"
#include "activities/util/ConfirmationActivity.h"
#include "components/IntegrationUi.h"
#include "components/UIScale.h"
#include "fontIds.h"
#include "network/WifiPowerSaveGuard.h"

void RecapActivity::onEnter() {
  Activity::onEnter();
  title = Recap::bookTitle();
  scope = Recap::scopeTitle();
  pendingRefresh = Recap::hasPendingRefresh();
  if (!scope.empty()) {
    char label[192];
    snprintf(label, sizeof(label), tr(STR_RECAP_THROUGH), scope.c_str());
    scope = label;
  }
  if (!Recap::hasRequest()) {
    message = StrId::STR_RECAP_UNSUPPORTED;
    requestUpdate();
    return;
  }
  if (Recap::loadCached(summary, &generatedAt, !network)) {
    requestUpdate();
    return;
  }
  if (!network) {
    // Draw this screen before the standard popup captures its backdrop. The
    // reader drawer and its unrelated actions must not remain behind consent.
    requestUpdateAndWait();
    auto confirmation = makeUniqueNoThrow<ConfirmationActivity>(
        renderer, mappedInput, tr(STR_STORY_SO_FAR), tr(STR_RECAP_CONFIRM), true, true, StrId::STR_RECAP_CREATE);
    if (!confirmation) {
      message = StrId::STR_MEMORY_ERROR;
      requestUpdate();
      return;
    }
    startActivityForResult(std::move(confirmation), [this](const ActivityResult& result) {
      if (result.isCancelled)
        finish();
      else
        restartForRecap();
    });
    return;
  }
  busy = true;
  auto wifi = makeUniqueNoThrow<WifiSelectionActivity>(renderer, mappedInput);
  if (!wifi) {
    busy = false;
    message = StrId::STR_MEMORY_ERROR;
    requestUpdate();
    return;
  }
  startActivityForResult(std::move(wifi), [this](const ActivityResult& result) {
    if (result.isCancelled) {
      busy = false;
      retryable = true;
      message = StrId::STR_WIFI_CONN_FAILED;
      requestUpdate();
      return;
    }
    message = StrId::STR_RECAP_PREPARING;
    requestUpdateAndWait();
    uint32_t retrySeconds = 0;
    const auto status = [this, &retrySeconds]() {
      WifiPowerSaveGuard guard;
      return Recap::generate(
          [](void* context, size_t done, size_t total) {
            auto& activity = *static_cast<RecapActivity*>(context);
            const uint32_t now = millis();
            const unsigned percent = total ? static_cast<unsigned>(std::min(done, total) * 100 / total) : 0;
            const bool boundary = !total || done >= total || activity.lastUploadPercent == 101;
            if (!boundary && (percent == activity.lastUploadPercent || now - activity.lastUploadRefresh < 5000)) return;
            activity.lastUploadRefresh = now;
            activity.lastUploadPercent = percent;
            activity.uploadStarted.store(true);
            activity.uploadDone.store(done);
            activity.uploadTotal.store(total);
            activity.requestUpdate(true);
          },
          this, &retrySeconds, [](void* p) { return static_cast<RecapActivity*>(p)->pollCancel(); });
    }();
    WiFi.disconnect(false);
    WiFi.mode(WIFI_OFF);
    if (status == "cancelled") {
      busy = false;
      silentRestartToReader(true);
      return;
    }
    std::string loaded;
    const bool ready = status == "ready" && Recap::loadCached(loaded, &generatedAt);
    {
      RenderLock lock(*this);
      busy = false;
      quotaWaitSeconds = retrySeconds;
      retryable = status == "network_error" || status == "busy" || status == "interrupted" ||
                  status == "generation_failed" || status == "service_unavailable" || status == "upload_required" ||
                  status == "upload_incomplete" || status == "storage_error" || status == "clock_error" ||
                  status == "low_memory";
      if (ready) {
        summary = std::move(loaded);
        pendingRefresh = false;
        message = StrId::STR_RECAP_ORIGIN;
      } else if (status == "quota_daily")
        message = StrId::STR_RECAP_QUOTA_DAILY;
      else if (status == "quota_minute") {
        message = StrId::STR_RECAP_QUOTA_MINUTE;
        retryAfterWait = retrySeconds > 0;
        retryAt = millis() + retrySeconds * 1000;
        retryable = !retryAfterWait;
      } else if (status == "budget_exhausted")
        message = StrId::STR_RECAP_QUOTA;
      else if (status == "needs_text")
        message = StrId::STR_RECAP_NEEDS_TEXT;
      else if (status == "book_too_large")
        message = StrId::STR_RECAP_BOOK_TOO_LARGE;
      else if (status == "context_too_large")
        message = StrId::STR_RECAP_CONTEXT_TOO_LARGE;
      else if (status == "unsupported_book")
        message = StrId::STR_RECAP_UNSUPPORTED;
      else if (status == "busy" || status == "interrupted")
        message = StrId::STR_RECAP_BUSY;
      else if (status == "storage_error")
        message = StrId::STR_RECAP_SAVE_FAILED;
      else if (status == "clock_error")
        message = StrId::STR_RECAP_CLOCK_ERROR;
      else if (status == "low_memory")
        message = StrId::STR_MEMORY_ERROR;
      else if (status == "not_configured" || status == "search_not_configured" ||
               status == "provider_configuration_error")
        message = StrId::STR_RECAP_SERVICE_ERROR;
      else
        message = StrId::STR_RECAP_FAILED;
    }
    if (!ready)
      LOG_ERR("RECAP", "Recap result=%s free=%u maxAlloc=%u", status.c_str(), ESP.getFreeHeap(), ESP.getMaxAllocHeap());
    requestUpdate();
  });
}

bool RecapActivity::pollCancel() {
  if (cancelRequested) return true;
  if (millis() - lastInputPoll < 20) return false;
  lastInputPoll = millis();
  mappedInput.update();
  cancelRequested = mappedInput.wasReleased(MappedInputManager::Button::Back) ||
                    IntegrationUi::tapped(mappedInput, renderer, MappedInputManager::Button::Back);
  return cancelRequested;
}

void RecapActivity::restartForRecap() {
  if (silentRestartToNetwork(NetworkBootTarget::RECAP)) return;
  retryable = true;
  message = StrId::STR_RECAP_SAVE_FAILED;
  requestUpdate();
}

void RecapActivity::recreate() {
  if (pendingRefresh) {
    restartForRecap();
    return;
  }
  auto confirmation = makeUniqueNoThrow<ConfirmationActivity>(
      renderer, mappedInput, tr(STR_STORY_SO_FAR), tr(STR_RECAP_RECREATE_CONFIRM), true, true, StrId::STR_RECAP_CREATE);
  if (!confirmation) {
    LOG_ERR("RECAP", "OOM opening recap confirmation");
    return;
  }
  startActivityForResult(std::move(confirmation), [this](const ActivityResult& result) {
    if (result.isCancelled) return;
    if (!Recap::requestRefresh()) {
      message = StrId::STR_RECAP_SAVE_FAILED;
      requestUpdate();
      return;
    }
    pendingRefresh = true;
    restartForRecap();
  });
}

void RecapActivity::loop() {
  if (busy) return;  // Network callbacks poll Back cooperatively.
  if (retryAfterWait && static_cast<int32_t>(millis() - retryAt) >= 0) {
    retryAfterWait = false;
    retryable = true;
    quotaWaitSeconds = 0;
    requestUpdate();  // One refresh when Retry becomes available, no 1 Hz ticker.
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Back) ||
      IntegrationUi::tapped(mappedInput, renderer, MappedInputManager::Button::Back)) {
    if (network)
      silentRestartToReader(true);
    else
      finish();
    return;
  }
  const bool confirm = mappedInput.wasReleased(MappedInputManager::Button::Confirm) ||
                       IntegrationUi::tapped(mappedInput, renderer, MappedInputManager::Button::Confirm);
  if (confirm) {
    if (!summary.empty())
      recreate();
    else if (retryable)
      restartForRecap();
    return;
  }
  if (summary.empty()) return;
  const auto swipe = mappedInput.wasSwipe();
  if (mappedInput.wasReleased(MappedInputManager::Button::Down) ||
      mappedInput.wasReleased(MappedInputManager::Button::Right) ||
      IntegrationUi::tapped(mappedInput, renderer, MappedInputManager::Button::Down) ||
      swipe == MappedInputManager::SwipeDir::Left || swipe == MappedInputManager::SwipeDir::Up) {
    page = std::min(page + 1, pages - 1);
    requestUpdate();
  } else if (mappedInput.wasReleased(MappedInputManager::Button::Up) ||
             mappedInput.wasReleased(MappedInputManager::Button::Left) ||
             IntegrationUi::tapped(mappedInput, renderer, MappedInputManager::Button::Up) ||
             swipe == MappedInputManager::SwipeDir::Right || swipe == MappedInputManager::SwipeDir::Down) {
    page = std::max(0, page - 1);
    requestUpdate();
  }
}

void RecapActivity::render(RenderLock&&) {
  renderer.clearScreen();
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto safe = IntegrationUi::safeArea(renderer);
  const auto header = IntegrationUi::headerRect(renderer, mappedInput);
  IntegrationUi::header(renderer, mappedInput, tr(STR_STORY_SO_FAR), !network);
  const int font = uiScaleSpec().bodyFontId;
  const int lineHeight = renderer.getLineHeight(font) + 4;
  const int width = std::max(1, safe.width - 2 * metrics.contentSidePadding);
  int y = header.y + header.height + metrics.verticalSpacing;
  const bool hasActions = !summary.empty() || (!busy && retryable);
  const int bottom = IntegrationUi::contentBottom(renderer, mappedInput, hasActions);
  const int x = safe.x + metrics.contentSidePadding;
  const auto block = [&](const char* text, int maximum, bool bold = false) {
    for (const auto& line : renderer.wrappedText(font, text, width, maximum)) {
      if (y + lineHeight > bottom) break;
      renderer.drawText(font, x, y, line.c_str(), true, bold ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR);
      y += lineHeight;
    }
  };
  if (!title.empty()) block(title.c_str(), 1, true);
  if (!scope.empty()) {
    block(scope.c_str(), 2);
    y += metrics.verticalSpacing;
  }
  const size_t total = uploadTotal.load();
  const StrId stage = busy ? (total                   ? StrId::STR_RECAP_UPLOADING
                              : !uploadStarted.load() ? StrId::STR_RECAP_PREPARING
                                                      : StrId::STR_RECAP_LOADING)
                           : message;
  if (summary.empty()) {
    if (stage != StrId::STR_NONE_OPT) block(I18N.get(stage), 6);
  } else {
    if (message == StrId::STR_RECAP_SAVE_FAILED) block(I18N.get(message), 3);
    // The short provenance line uses the existing small UI font; the recap
    // itself follows the user's UI size, without adding any font assets.
    renderer.drawText(UI_10_FONT_ID, x, y, tr(STR_RECAP_ORIGIN));
    y += renderer.getLineHeight(UI_10_FONT_ID) + metrics.verticalSpacing;
    if (generatedAt) {
      const time_t time = generatedAt;
      struct tm date{};
      gmtime_r(&time, &date);
      char value[24], label[64];
      snprintf(value, sizeof(value), "%04d-%02d-%02d", date.tm_year + 1900, date.tm_mon + 1, date.tm_mday);
      snprintf(label, sizeof(label), tr(STR_RECAP_SAVED_DATE), value);
      renderer.drawText(UI_10_FONT_ID, x, y, label);
      y += renderer.getLineHeight(UI_10_FONT_ID) + metrics.verticalSpacing;
    }
  }
  if (!busy && summary.empty() && quotaWaitSeconds && message != StrId::STR_RECAP_QUOTA_DAILY) {
    char wait[128];
    const bool minutes = quotaWaitSeconds >= 60;
    snprintf(wait, sizeof(wait), minutes ? tr(STR_RECAP_QUOTA_WAIT_MINUTES) : tr(STR_RECAP_QUOTA_WAIT_SECONDS),
             static_cast<unsigned>(minutes ? (quotaWaitSeconds + 59) / 60 : quotaWaitSeconds));
    block(wait, 3);
  }
  if (!summary.empty()) {
    const int perPage = std::max(1, (bottom - y - lineHeight - metrics.verticalSpacing) / lineHeight);
    if (lineWidth != width || lineFont != font) {
      lines = renderer.wrappedText(font, summary.c_str(), width, 256);
      lineWidth = width;
      lineFont = font;
    }
    pages = std::max(1, static_cast<int>((lines.size() + perPage - 1) / perPage));
    page = std::clamp(page, 0, pages - 1);
    for (int i = page * perPage; i < static_cast<int>(lines.size()) && i < (page + 1) * perPage; ++i) {
      renderer.drawText(font, x, y, lines[i].c_str());
      y += lineHeight;
    }
    if (pages > 1) {
      char counter[32];
      snprintf(counter, sizeof(counter), tr(STR_RECAP_PAGE), page + 1, pages);
      renderer.drawText(UI_10_FONT_ID, x, bottom - renderer.getLineHeight(UI_10_FONT_ID), counter);
    }
  }
  if (busy && total) {
    char progress[96];
    snprintf(progress, sizeof(progress), tr(STR_RECAP_UPLOAD_PROGRESS),
             static_cast<unsigned>(std::min(uploadDone.load(), total) * 100 / total));
    y += metrics.verticalSpacing;
    block(progress, 2);
  }
  const bool generating = busy && uploadStarted.load() && total == 0;
  IntegrationUi::actions(renderer, mappedInput, busy && !generating ? tr(STR_CANCEL) : tr(STR_BACK),
                         !summary.empty()                ? (pendingRefresh ? tr(STR_RETRY) : tr(STR_RECAP_RECREATE))
                         : !busy && retryable ? tr(STR_RETRY)
                                                         : "",
                         !summary.empty() && page > 0 ? tr(STR_DIR_UP) : "",
                         !summary.empty() && page + 1 < pages ? tr(STR_DIR_DOWN) : "");
  renderer.displayBuffer();
}
