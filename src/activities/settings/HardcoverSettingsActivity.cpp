#include "HardcoverSettingsActivity.h"

#include <FontCacheManager.h>
#include <GfxRenderer.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>

#include "HardcoverClient.h"
#include "HardcoverCredentialStore.h"
#include "MappedInputManager.h"
#include "SilentRestart.h"
#include "activities/util/ConfirmationActivity.h"
#include "components/IntegrationUi.h"
#include "components/UITheme.h"
#include "fontIds.h"

namespace {
const StrId kMenuItems[3] = {StrId::STR_HARDCOVER_API_KEY, StrId::STR_HARDCOVER_CHECK_ACCOUNT,
                             StrId::STR_HARDCOVER_REMOVE_ACCOUNT};

int drawWrappedLineBlock(const GfxRenderer& renderer, const int fontId, const int x, int y, const int maxWidth,
                         const char* text, const int maxLines = 2) {
  const auto lines = renderer.wrappedText(fontId, text, maxWidth, maxLines);
  const int lineHeight = renderer.getLineHeight(fontId) + 4;
  for (const auto& line : lines) {
    renderer.drawText(fontId, x, y, line.c_str());
    y += lineHeight;
  }
  return y;
}

}  // namespace

void HardcoverSettingsActivity::onEnter() {
  Activity::onEnter();
  HARDCOVER_STORE.loadFromFile();
  requestUpdate();
}

void HardcoverSettingsActivity::onExit() {
  Activity::onExit();
  if (auto* const fontCache = renderer.getFontCacheManager()) {
    fontCache->clearCache();
  }
  if (!keepNetworkForParent) {
    HardcoverClient::shutdownNetwork();
  }
}

void HardcoverSettingsActivity::loop() {
  if (mappedInput.wasPressed(MappedInputManager::Button::Back) ||
      IntegrationUi::tapped(mappedInput, renderer, MappedInputManager::Button::Back)) {
    finishAfterBackPress();
    return;
  }
  int touched = -1;
  const bool tapped =
      mappedInput.wasItemTapped(touched) && touched >= 0 && touched < (HARDCOVER_STORE.hasApiToken() ? Count : 1);
  if (tapped) selectedIndex = touched;
  if (tapped || mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    handleSelection();
    return;
  }
  buttonNavigator.onNext([this] {
    selectedIndex = (selectedIndex + 1) % (HARDCOVER_STORE.hasApiToken() ? Count : 1);
    requestUpdate();
  });
  buttonNavigator.onPrevious([this] {
    selectedIndex = (selectedIndex + Count - 1) % (HARDCOVER_STORE.hasApiToken() ? Count : 1);
    requestUpdate();
  });
}

void HardcoverSettingsActivity::handleSelection() {
  if (selectedIndex == ImportKey) {
    const bool imported = HARDCOVER_STORE.importTokenFile();
    feedback = imported ? StrId::STR_HARDCOVER_TOKEN_IMPORTED : StrId::STR_HARDCOVER_TOKEN_MISSING;
    switch (HARDCOVER_STORE.getImportError()) {
      case HardcoverCredentialStore::ImportError::Invalid:
        feedback = StrId::STR_HARDCOVER_TOKEN_INVALID;
        break;
      case HardcoverCredentialStore::ImportError::TooLarge:
        feedback = StrId::STR_HARDCOVER_TOKEN_TOO_LARGE;
        break;
      case HardcoverCredentialStore::ImportError::LowMemory:
        feedback = StrId::STR_MEMORY_ERROR;
        break;
      case HardcoverCredentialStore::ImportError::SaveFailed:
        feedback = StrId::STR_HARDCOVER_TOKEN_SAVE_FAILED;
        break;
      case HardcoverCredentialStore::ImportError::SourceRetained:
        feedback = StrId::STR_HARDCOVER_TOKEN_SOURCE_RETAINED;
        break;
      default:
        break;
    }
    requestUpdate();
  } else if (selectedIndex == Authenticate) {
    if (!HARDCOVER_STORE.hasApiToken()) {
      feedback = StrId::STR_HARDCOVER_TOKEN_MISSING;
      requestUpdate();
      return;
    }
    if (!HARDCOVER_STORE.saveToFile()) {
      LOG_ERR("HDC", "Could not persist API token before minimal authentication boot");
      feedback = StrId::STR_HARDCOVER_AUTH_START_FAILED;
      requestUpdate();
      return;
    }
    if (bookOrigin) {
      setResult(HardcoverResult{true});
      finish();
    } else
      silentRestartToNetwork(NetworkBootTarget::HARDCOVER_AUTH, keepNetworkForParent ? 2 : 0);
  } else if (selectedIndex == ClearKey) {
    auto confirm = makeUniqueNoThrow<ConfirmationActivity>(renderer, mappedInput, tr(STR_HARDCOVER_REMOVE_ACCOUNT),
                                                           tr(STR_HARDCOVER_REMOVE_CONFIRM));
    if (!confirm) {
      LOG_ERR("HDC", "OOM opening account removal confirmation");
      feedback = StrId::STR_MEMORY_ERROR;
      requestUpdate();
      return;
    }
    startActivityForResult(std::move(confirm), [this](const ActivityResult& result) {
      if (!result.isCancelled) {
        feedback = HARDCOVER_STORE.clearApiToken() ? StrId::STR_HARDCOVER_ACCOUNT_REMOVED
                                                   : StrId::STR_HARDCOVER_TOKEN_SAVE_FAILED;
      }
      selectedIndex = 0;
      requestUpdate();
    });
  }
}

void HardcoverSettingsActivity::render(RenderLock&&) {
  renderer.clearScreen();
  const auto& metrics = UITheme::getInstance().getMetrics();
  const Rect safe = IntegrationUi::safeArea(renderer);
  const int pageWidth = safe.width;
  const auto header = IntegrationUi::headerRect(renderer, mappedInput);
  IntegrationUi::header(renderer, mappedInput, tr(STR_HARDCOVER), bookOrigin);

  const int contentTop = header.y + header.height + metrics.verticalSpacing;
  const int contentBottom = IntegrationUi::contentBottom(renderer, mappedInput);
  int listTop = contentTop;
  const char* accountState = !HARDCOVER_STORE.hasApiToken()    ? tr(STR_HARDCOVER_NO_ACCOUNT)
                             : HARDCOVER_STORE.getUserId() > 0 ? HARDCOVER_STORE.getUsername().c_str()
                                                               : tr(STR_HARDCOVER_KEY_UNVERIFIED);
  GUI.drawSubHeader(renderer, Rect{safe.x, listTop, pageWidth, metrics.tabBarHeight}, accountState);
  listTop += metrics.tabBarHeight + metrics.verticalSpacing;
  if (feedback != StrId::STR_NONE_OPT) {
    listTop = drawWrappedLineBlock(renderer, UI_10_FONT_ID, safe.x + metrics.contentSidePadding, listTop,
                                   pageWidth - metrics.contentSidePadding * 2, I18N.get(feedback), 3);
    listTop += metrics.verticalSpacing;
  }
  if (!HARDCOVER_STORE.hasApiToken()) {
    const int textX = safe.x + metrics.contentSidePadding;
    const int textWidth = pageWidth - metrics.contentSidePadding * 2;
    int y = listTop + 8;
    y = drawWrappedLineBlock(renderer, UI_10_FONT_ID, textX, y, textWidth, tr(STR_HARDCOVER_SETUP_HINT));
    y = drawWrappedLineBlock(renderer, UI_10_FONT_ID, textX, y + 4, textWidth, tr(STR_HARDCOVER_TOKEN_PATH));
    y = drawWrappedLineBlock(renderer, UI_10_FONT_ID, textX, y + 4, textWidth, tr(STR_HARDCOVER_SETUP_HINT_2));
    y = drawWrappedLineBlock(renderer, UI_10_FONT_ID, textX, y + 4, textWidth, tr(STR_HARDCOVER_SETUP_HINT_3));
    listTop = y + metrics.verticalSpacing;
  } else {
    listTop =
        drawWrappedLineBlock(renderer, UI_10_FONT_ID, safe.x + metrics.contentSidePadding, listTop,
                             pageWidth - metrics.contentSidePadding * 2, tr(STR_HARDCOVER_ACCOUNT_QUEUE_NOTE), 3) +
        metrics.verticalSpacing;
  }
  GUI.drawList(
      renderer, Rect{safe.x, listTop, pageWidth, std::max(0, contentBottom - listTop)},
      HARDCOVER_STORE.hasApiToken() ? Count : 1, selectedIndex,
      [](int index) { return std::string(I18N.get(kMenuItems[index])); }, nullptr, nullptr,
      [](int index) {
        if (index == ImportKey)
          return HARDCOVER_STORE.hasApiToken() ? std::string("******") : std::string(tr(STR_NOT_SET));
        if (index == Authenticate) return HARDCOVER_STORE.getUsername();
        return std::string("");
      },
      true);

  const bool touch = mappedInput.hasTouchHardware();
  IntegrationUi::actions(renderer, mappedInput, tr(STR_BACK), touch ? "" : tr(STR_SELECT),
                         !touch && HARDCOVER_STORE.hasApiToken() ? tr(STR_DIR_UP) : "",
                         !touch && HARDCOVER_STORE.hasApiToken() ? tr(STR_DIR_DOWN) : "");
  renderer.displayBuffer();
}
