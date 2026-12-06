#include "ShadowLibraryActivity.h"

#include <Bitmap.h>
#include <EpubDownloadValidation.h>
#include <GfxRenderer.h>
#include <HalStorage.h>
#include <I18n.h>
#include <JpegToBmpConverter.h>
#include <Memory.h>
#include <SdCardFontSystem.h>
#include <WiFi.h>

#include <algorithm>
#include <cctype>

#include "CrossPointState.h"
#include "MappedInputManager.h"
#include "SilentRestart.h"
#include "activities/home/FileBrowserActivity.h"
#include "activities/network/WifiSelectionActivity.h"
#include "activities/util/KeyboardEntryActivity.h"
#include "components/IntegrationUi.h"
#include "components/TouchHeaderBackButton.h"
#include "components/TouchRegistry.h"
#include "components/UIScale.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"
#include "fontIds.h"
#include "network/HttpDownloader.h"
#include "network/ShadowLibrarySettings.h"
#include "util/BookCacheUtils.h"
#include "util/StringUtils.h"

void ShadowLibraryActivity::onEnter() {
  Activity::onEnter();
  sdFontSystem.releaseLoadedFont(renderer);
  state = State::CHECK_WIFI;
  resultCount = 0;
  selectedIndex = 0;
  consumeConfirm = false;
  errorMessage.clear();
  statusMessage = tr(STR_CHECKING_WIFI);
  requestUpdate();

  results = makeUniqueNoThrow<ShadowLibraryBook[]>(MAX_SHADOW_LIBRARY_RESULTS);
  if (!results) {
    state = State::ERROR;
    errorMessage = tr(STR_MEMORY_ERROR);
    requestUpdate();
    return;
  }
  ShadowLibrarySettings::instance().loadFromFile();
  checkAndConnectWifi();
}

void ShadowLibraryActivity::onExit() {
  Activity::onExit();
  results.reset();
  detailLines.clear();
  resultCount = 0;
  if (openAfterExit) {
    WiFi.disconnect(false);
    silentRestartToReader(true);
    return;
  }
  if (WiFi.getMode() != WIFI_MODE_NULL) {
    WiFi.disconnect(false);
    delay(30);
    silentRestart();
  }
}

bool ShadowLibraryActivity::preventAutoSleep() {
  return state == State::CHECK_WIFI || state == State::WIFI_SELECTION || state == State::SEARCH_INPUT ||
         state == State::SEARCHING || state == State::DOWNLOADING;
}

void ShadowLibraryActivity::loop() {
  using Button = MappedInputManager::Button;
  if (state == State::WIFI_SELECTION || state == State::SEARCH_INPUT || state == State::SEARCHING ||
      state == State::DOWNLOADING)
    return;
  const auto released = [&](Button button) {
    return mappedInput.wasReleased(button) || IntegrationUi::tapped(mappedInput, renderer, button);
  };
  if (consumeConfirm && mappedInput.wasReleased(Button::Confirm)) {
    consumeConfirm = false;
    return;
  }
  if (state == State::BROWSING && deferredCoverAction != CoverAction::None) {
    const auto action = deferredCoverAction;
    deferredCoverAction = CoverAction::None;
    if (action == CoverAction::Home)
      onGoHome();
    else if (action == CoverAction::Back)
      launchSearch();
    else if (action == CoverAction::Confirm && resultCount)
      showDetails();
    else if (action == CoverAction::Next)
      moveSelection(1);
    else if (action == CoverAction::Previous)
      moveSelection(-1);
    return;
  }
  if (state == State::ERROR) {
    if (released(Button::Confirm))
      checkAndConnectWifi();
    else if (released(Button::Back)) {
      if (lastRequest == Request::Download && resultCount)
        showDetails();
      else
        launchSearch();
    }
    return;
  }
  if (state == State::COMPLETED) {
    if (released(Button::Back)) {
      state = State::BROWSING;
      loadVisibleCoverThumbnails();
    } else if (released(Button::Confirm)) {
      const auto previous = APP_STATE.openEpubPath;
      APP_STATE.openEpubPath = downloadedPath;
      if (!APP_STATE.saveToFile()) {
        APP_STATE.openEpubPath = previous;
        LOG_ERR("SHADOW", "Could not persist downloaded book for reader restart");
        errorMessage = tr(STR_LIBGEN_OPEN_SAVE_FAILED);
        requestUpdate();
      } else {
        openAfterExit = true;
        finish();
      }
    }
    return;
  }
  if (state == State::CHECK_WIFI) {
    if (released(Button::Back)) onGoHome();
    return;
  }
  if (state == State::DETAILS) {
    if (released(Button::Back)) {
      state = State::BROWSING;
      loadVisibleCoverThumbnails();
      return;
    }
    if (released(Button::Confirm)) {
      downloadBook(results[selectedIndex]);
      return;
    }
    const auto swipe = mappedInput.wasSwipe();
    if ((released(Button::Down) || swipe == MappedInputManager::SwipeDir::Up ||
         swipe == MappedInputManager::SwipeDir::Left) &&
        detailPage + 1 < detailPages) {
      ++detailPage;
      requestUpdate();
    } else if ((released(Button::Up) || swipe == MappedInputManager::SwipeDir::Down ||
                swipe == MappedInputManager::SwipeDir::Right) &&
               detailPage > 0) {
      --detailPage;
      requestUpdate();
    }
    return;
  }
  if (state != State::BROWSING) return;
  if (TouchHeaderBackButton::wasTapped(mappedInput, IntegrationUi::headerRect(renderer, mappedInput))) {
    onGoHome();
    return;
  }
  if (released(Button::Back)) {
    launchSearch();
    return;
  }
  int tapX = 0, tapY = 0, index = -1;
  if (mappedInput.wasScreenTapped(tapX, tapY) &&
      TouchRegistry::getInstance().hitTest(tapX, tapY, TouchRegistry::Item, index) && index >= 0 &&
      index < static_cast<int>(resultCount)) {
    selectedIndex = index;
    showDetails();
    return;
  }
  if (released(Button::Confirm) && resultCount) {
    showDetails();
    return;
  }
  if (resultCount) {
    buttonNavigator.onNext([this] { moveSelection(1); });
    buttonNavigator.onPrevious([this] { moveSelection(-1); });
    buttonNavigator.onNextContinuous([this] { moveSelection(1, true); });
    buttonNavigator.onPreviousContinuous([this] { moveSelection(-1, true); });
    const auto swipe = mappedInput.wasSwipe();
    if (swipe == MappedInputManager::SwipeDir::Up || swipe == MappedInputManager::SwipeDir::Left)
      moveSelection(1, true);
    else if (swipe == MappedInputManager::SwipeDir::Down || swipe == MappedInputManager::SwipeDir::Right)
      moveSelection(-1, true);
  }
  // Each idle iteration handles one bounded, cancellable thumbnail job.
  if (nextCover < lastCover && millis() >= coverDue && !mappedInput.wasAnyPressed() && !mappedInput.wasAnyReleased()) {
    prepareCoverThumbnails(nextCover++, 1);
    coverDue = millis() + 250;
    requestUpdate();
  }
}

void ShadowLibraryActivity::showDetails() {
  if (!resultCount || selectedIndex < 0 || selectedIndex >= static_cast<int>(resultCount)) return;
  state = State::DETAILS;
  detailLines.clear();
  detailPage = 0;
  detailWidth = 0;
  requestUpdate();
}

void ShadowLibraryActivity::moveSelection(int direction, bool page) {
  // Let navigation settle before spending time on a new TLS/image job.
  coverDue = millis() + 800;
  if (!resultCount) return;
  const int oldPage = selectedIndex / itemsPerPage();
  selectedIndex = page
                      ? (direction > 0 ? ButtonNavigator::nextPageIndex(selectedIndex, resultCount, itemsPerPage())
                                       : ButtonNavigator::previousPageIndex(selectedIndex, resultCount, itemsPerPage()))
                      : (direction > 0 ? ButtonNavigator::nextIndex(selectedIndex, resultCount)
                                       : ButtonNavigator::previousIndex(selectedIndex, resultCount));
  if (selectedIndex / itemsPerPage() != oldPage) loadVisibleCoverThumbnails();
  requestUpdate();
}

void ShadowLibraryActivity::pruneCoverCache() {
  if (!Storage.exists(COVER_CACHE_DIR)) return;
  auto directory = Storage.open(COVER_CACHE_DIR);
  if (!directory || !directory.isDirectory()) {
    directory.close();
    return;
  }
  size_t kept = 0, bytes = 0;
  for (;;) {
    auto file = directory.openNextFile();
    if (!file) {
      file.close();
      break;
    }
    char name[48] = {};
    file.getName(name, sizeof(name));
    const size_t length = strlen(name), size = file.size();
    const bool bmp = !file.isDirectory() && length == 36 && strcmp(name + 32, ".bmp") == 0;
    file.close();
    if (!bmp) {
      // A power interruption can leave the temporary JPEG. It is never reused.
      if (length == 36 && strcmp(name + 32, ".jpg") == 0 && strspn(name, "0123456789abcdefABCDEF") == 32) {
        char path[96];
        snprintf(path, sizeof(path), "%s/%s", COVER_CACHE_DIR, name);
        if (!Storage.remove(path)) LOG_ERR("SHADOW", "Could not remove stale cover JPEG");
      }
      continue;
    }
    bool visible = false;
    for (size_t i = 0; i < resultCount; ++i)
      if (results[i].md5.size() == 32 && strncmp(name, results[i].md5.c_str(), 32) == 0) visible = true;
    if (visible || (kept < 64 && size <= 256 * 1024 - bytes)) {
      if (!visible) {
        ++kept;
        bytes += size;
      }
      continue;
    }
    char path[96];
    snprintf(path, sizeof(path), "%s/%s", COVER_CACHE_DIR, name);
    if (!Storage.remove(path)) LOG_ERR("SHADOW", "Could not evict old cover thumbnail");
  }
  directory.close();
}

int ShadowLibraryActivity::itemsPerPage() const {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto header = IntegrationUi::headerRect(renderer, mappedInput);
  const int height = IntegrationUi::contentBottom(renderer, mappedInput, true) - header.y - header.height -
                     metrics.verticalSpacing - renderer.getLineHeight(UI_10_FONT_ID) - 8;
  return std::clamp(height / (COVER_HEIGHT + 16), 1, PAGE_ITEMS);
}

void ShadowLibraryActivity::render(RenderLock&&) {
  renderer.clearScreen();
  const auto safe = IntegrationUi::safeArea(renderer);
  const auto header = IntegrationUi::headerRect(renderer, mappedInput);
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int font = uiScaleSpec().bodyFontId;
  const int lineHeight = renderer.getLineHeight(font) + 4;
  const int x = safe.x + metrics.contentSidePadding;
  const int width = std::max(1, safe.width - 2 * metrics.contentSidePadding);
  const int contentTop = header.y + header.height + metrics.verticalSpacing;
  int y = contentTop;
  const bool footer =
      state == State::BROWSING || state == State::DETAILS || state == State::ERROR || state == State::COMPLETED;
  const int bottom = IntegrationUi::contentBottom(renderer, mappedInput, footer);
  char heading[160];
  snprintf(heading, sizeof(heading), tr(STR_LIBGEN_QUERY_FORMAT), lastQuery.data());
  IntegrationUi::header(
      renderer, mappedInput,
      lastQuery[0] && (state == State::BROWSING || state == State::DETAILS) ? heading : tr(STR_SHADOW_LIBRARY));
  const auto block = [&](const char* text, int maximum, bool bold = false) {
    for (const auto& line : renderer.wrappedText(font, text, width, maximum)) {
      if (y + lineHeight > bottom) break;
      renderer.drawText(font, x, y, line.c_str(), true, bold ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR);
      y += lineHeight;
    }
    y += metrics.verticalSpacing;
  };
  if (state == State::CHECK_WIFI || state == State::SEARCHING || state == State::SEARCH_INPUT) {
    block(statusMessage.empty() ? tr(STR_LOADING) : statusMessage.c_str(), 4);
    IntegrationUi::actions(renderer, mappedInput, tr(STR_BACK));
  } else if (state == State::ERROR) {
    block(tr(STR_ERROR_MSG), 1, true);
    block(errorMessage.c_str(), 6);
    IntegrationUi::actions(renderer, mappedInput, tr(STR_BACK), tr(STR_RETRY));
  } else if (state == State::DOWNLOADING) {
    block(tr(STR_DOWNLOADING), 1, true);
    block(statusMessage.c_str(), 3);
    if (downloadTotal && y + 20 < bottom)
      GUI.drawProgressBar(renderer, Rect{x, y, width, 20}, downloadProgress, downloadTotal);
    IntegrationUi::actions(renderer, mappedInput, tr(STR_CANCEL));
  } else if (state == State::COMPLETED) {
    block(tr(STR_LIBGEN_DOWNLOAD_COMPLETE), 2, true);
    block(statusMessage.c_str(), 3);
    block(tr(STR_LIBGEN_SAVED_TO), 1);
    block(downloadedPath.c_str(), 4);
    if (!errorMessage.empty()) block(errorMessage.c_str(), 3);
    IntegrationUi::actions(renderer, mappedInput, tr(STR_BACK), tr(STR_OPEN));
  } else if (state == State::DETAILS && resultCount) {
    if (detailWidth != width || detailFont != font) {
      // At most 64 wrapped lines for bounded metadata; retained for page turns.
      detailLines.clear();
      detailLines.reserve(64);
      const auto append = [&](const std::string& text) {
        if (text.empty() || detailLines.size() >= 63) return;
        for (auto& line : renderer.wrappedText(font, text.c_str(), width, 63 - detailLines.size()))
          detailLines.push_back(std::move(line));
        detailLines.emplace_back();
      };
      const auto& book = results[selectedIndex];
      append(book.title);
      append(book.author);
      append(book.language + (book.language.empty() || book.year.empty() ? "" : " · ") + book.year);
      append(book.format + (book.format.empty() || book.size.empty() ? "" : " · ") + book.size);
      detailWidth = width;
      detailFont = font;
    }
    const int perPage = std::max(1, (bottom - y - lineHeight) / lineHeight);
    detailPages = std::max(1, static_cast<int>((detailLines.size() + perPage - 1) / perPage));
    detailPage = std::clamp(detailPage, 0, detailPages - 1);
    for (int i = detailPage * perPage; i < static_cast<int>(detailLines.size()) && i < (detailPage + 1) * perPage;
         ++i) {
      renderer.drawText(font, x, y, detailLines[i].c_str());
      y += lineHeight;
    }
    if (detailPages > 1) {
      char counter[32];
      snprintf(counter, sizeof(counter), tr(STR_RECAP_PAGE), detailPage + 1, detailPages);
      renderer.drawText(UI_10_FONT_ID, x, bottom - renderer.getLineHeight(UI_10_FONT_ID), counter);
    }
    IntegrationUi::actions(renderer, mappedInput, tr(STR_BACK), tr(STR_DOWNLOAD), detailPage > 0 ? tr(STR_DIR_UP) : "",
                           detailPage + 1 < detailPages ? tr(STR_DIR_DOWN) : "");
  } else if (!resultCount) {
    block(tr(STR_SHADOW_LIBRARY_NO_RESULTS), 4);
    IntegrationUi::actions(renderer, mappedInput, tr(STR_SEARCH), "", "", "", true);
  } else {
    const int pageItems = itemsPerPage();
    const int pageStart = selectedIndex / pageItems * pageItems;
    const int cardHeight = (bottom - contentTop - renderer.getLineHeight(UI_10_FONT_ID) - 8) / pageItems;
    for (int row = 0; row < pageItems && pageStart + row < static_cast<int>(resultCount); ++row) {
      const Rect rect{safe.x, contentTop + row * cardHeight, safe.width, cardHeight};
      renderResultCard(pageStart + row, rect.x, rect.y, rect.width, rect.height, pageStart + row == selectedIndex);
      TouchRegistry::getInstance().add(rect, pageStart + row, TouchRegistry::Item);
    }
    char counter[80];
    snprintf(counter, sizeof(counter), tr(STR_LIBGEN_PAGE_FORMAT), selectedIndex / pageItems + 1,
             (static_cast<int>(resultCount) + pageItems - 1) / pageItems, static_cast<int>(resultCount));
    renderer.drawText(UI_10_FONT_ID, x, bottom - renderer.getLineHeight(UI_10_FONT_ID), counter);
    IntegrationUi::actions(renderer, mappedInput, tr(STR_SEARCH), tr(STR_LIBGEN_DETAILS),
                           mappedInput.hasTouchHardware() ? "" : tr(STR_DIR_UP),
                           mappedInput.hasTouchHardware() ? "" : tr(STR_DIR_DOWN), true);
  }
  renderer.displayBuffer();
}

void ShadowLibraryActivity::renderResultCard(const int index, const int x, const int y, const int width,
                                             const int height, const bool selected) const {
  const auto& book = results[index];
  constexpr int coverCornerRadius = 2;
  const bool textBlack = true;

  const int coverX = x + 12;
  const int coverY = y + std::max(4, (height - COVER_HEIGHT) / 2);
  bool coverDrawn = false;
  if (!book.coverBmpPath.empty() && Storage.exists(book.coverBmpPath.c_str())) {
    FsFile file;
    if (Storage.openFileForRead("SLIB", book.coverBmpPath, file)) {
      Bitmap bitmap(file);
      if (bitmap.parseHeaders() == BmpReaderError::Ok && bitmap.getWidth() > 0 && bitmap.getHeight() > 0) {
        renderer.fillRoundedRect(coverX, coverY, COVER_WIDTH, COVER_HEIGHT, coverCornerRadius, Color::White);
        renderer.drawBitmap(bitmap, coverX, coverY, COVER_WIDTH, COVER_HEIGHT);
        renderer.maskRoundedRectOutsideCorners(coverX, coverY, COVER_WIDTH, COVER_HEIGHT, coverCornerRadius,
                                               Color::White);
        renderer.drawRoundedRect(coverX, coverY, COVER_WIDTH, COVER_HEIGHT, 2, coverCornerRadius, true);
        coverDrawn = true;
      }
      file.close();
    }
  }
  if (!coverDrawn) {
    renderer.fillRoundedRect(coverX, coverY, COVER_WIDTH, COVER_HEIGHT, coverCornerRadius, Color::White);
    renderer.drawRoundedRect(coverX, coverY, COVER_WIDTH, COVER_HEIGHT, 2, coverCornerRadius, true);
    drawLucideIcon(renderer, icon_book_marked_32, coverX + (COVER_WIDTH - 32) / 2, coverY + (COVER_HEIGHT - 32) / 2);
  }

  if (selected) {
    renderer.drawRoundedRect(x + 3, y + 2, width - 6, height - 4, 2, UITheme::getInstance().getMetrics().listRowRadius,
                             true);
  }

  const int textX = coverX + COVER_WIDTH + 18;
  const int textWidth = x + width - textX - 12;
  const int lineHeight = renderer.getLineHeight(UI_10_FONT_ID);
  const auto titleLines = renderer.wrappedText(UI_10_FONT_ID, book.title.c_str(), textWidth, 2, EpdFontFamily::BOLD);
  int textY = coverY;
  for (const auto& line : titleLines) {
    renderer.drawText(UI_10_FONT_ID, textX, textY, line.c_str(), textBlack, EpdFontFamily::BOLD);
    textY += lineHeight;
  }
  if (!book.author.empty()) {
    const auto author = renderer.truncatedText(UI_10_FONT_ID, book.author.c_str(), textWidth);
    renderer.drawText(UI_10_FONT_ID, textX, textY, author.c_str(), textBlack);
    textY += lineHeight;
  }

  textY += 8;
  std::string edition = book.language;
  if (!book.year.empty()) edition += (edition.empty() ? "" : " · ") + book.year;
  if (!edition.empty()) {
    const auto line = renderer.truncatedText(UI_10_FONT_ID, edition.c_str(), textWidth);
    renderer.drawText(UI_10_FONT_ID, textX, textY, line.c_str(), textBlack);
    textY += lineHeight;
  }
  std::string fileInfo = book.format;
  std::transform(fileInfo.begin(), fileInfo.end(), fileInfo.begin(),
                 [](const unsigned char c) { return static_cast<char>(std::toupper(c)); });
  if (!book.size.empty()) fileInfo += (fileInfo.empty() ? "" : " · ") + book.size;
  if (!fileInfo.empty()) {
    const auto line = renderer.truncatedText(UI_10_FONT_ID, fileInfo.c_str(), textWidth);
    renderer.drawText(UI_10_FONT_ID, textX, textY, line.c_str(), textBlack);
  }
}

void ShadowLibraryActivity::prepareCoverThumbnails(const size_t firstResult, const size_t count) {
  if (!Storage.ensureDirectoryExists(COVER_CACHE_DIR)) {
    LOG_ERR("SHADOW", "Failed to create LibGen cover cache directory");
    return;
  }

  const size_t endResult = std::min(resultCount, firstResult + count);
  for (size_t i = firstResult; i < endResult; ++i) {
    auto& book = results[i];
    book.coverBmpPath.clear();
    if (book.coverUrl.empty() || book.md5.size() != 32 ||
        book.md5.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos)
      continue;

    const std::string basePath = std::string(COVER_CACHE_DIR) + "/" + book.md5;
    const std::string jpgPath = basePath + ".jpg";
    const std::string bmpPath = basePath + ".bmp";
    book.coverBmpPath = bmpPath;
    if (Storage.exists(bmpPath.c_str())) {
      FsFile cachedBmp;
      bool validCache = Storage.openFileForRead("SLIB", bmpPath, cachedBmp);
      if (validCache) {
        Bitmap bitmap(cachedBmp);
        validCache = bitmap.parseHeaders() == BmpReaderError::Ok && bitmap.getWidth() == COVER_WIDTH &&
                     bitmap.getHeight() == COVER_HEIGHT;
        cachedBmp.close();
      }
      if (validCache) continue;
      LOG_DBG("SHADOW", "Removing invalid LibGen cover cache for %s", book.md5.c_str());
      Storage.remove(bmpPath.c_str());
    }

    HttpDownloader::DownloadOptions options;
    options.bufferSize = 1024;
    options.transport = HttpDownloader::Transport::WOLFSSL;
    options.timeoutMs = 3000;
    options.maximumBytes = 512 * 1024;
    options.shouldCancel = [this] {
      mappedInput.update();
      if (mappedInput.wasReleased(MappedInputManager::Button::Confirm))
        deferredCoverAction = CoverAction::Confirm;
      else if (IntegrationUi::tapped(mappedInput, renderer, MappedInputManager::Button::Confirm))
        deferredCoverAction = CoverAction::Confirm;
      else if (TouchHeaderBackButton::wasTapped(mappedInput, IntegrationUi::headerRect(renderer, mappedInput)))
        deferredCoverAction = CoverAction::Home;
      else if (mappedInput.wasReleased(MappedInputManager::Button::Back) ||
               IntegrationUi::tapped(mappedInput, renderer, MappedInputManager::Button::Back))
        deferredCoverAction = CoverAction::Back;
      buttonNavigator.onNextPress([this] { deferredCoverAction = CoverAction::Next; });
      buttonNavigator.onPreviousPress([this] { deferredCoverAction = CoverAction::Previous; });
      int x = 0, y = 0, id = -1;
      if (mappedInput.wasScreenTapped(x, y) && TouchRegistry::getInstance().hitTest(x, y, TouchRegistry::Item, id) &&
          id >= 0 && id < static_cast<int>(resultCount)) {
        selectedIndex = id;
        deferredCoverAction = CoverAction::Confirm;
      }
      const auto swipe = mappedInput.wasSwipe();
      if (swipe == MappedInputManager::SwipeDir::Up || swipe == MappedInputManager::SwipeDir::Left)
        deferredCoverAction = CoverAction::Next;
      else if (swipe == MappedInputManager::SwipeDir::Down || swipe == MappedInputManager::SwipeDir::Right)
        deferredCoverAction = CoverAction::Previous;
      return deferredCoverAction != CoverAction::None;
    };
    const auto result = HttpDownloader::downloadToFile(book.coverUrl, jpgPath, nullptr, nullptr, "", "", options);
    if (result != HttpDownloader::OK) {
      Storage.remove(jpgPath.c_str());
      book.coverBmpPath.clear();
      if (result == HttpDownloader::ABORTED) {
        nextCover = i;  // Retry this thumbnail once navigation settles.
        return;
      }
      LOG_ERR("SHADOW", "Failed to download LibGen cover for %s", book.md5.c_str());
      continue;
    }

    FsFile jpg;
    FsFile bmp;
    bool success = Storage.openFileForRead("SLIB", jpgPath, jpg) && Storage.openFileForWrite("SLIB", bmpPath, bmp);
    if (success) {
      success = JpegToBmpConverter::jpegFileTo1BitBmpStreamWithSize(jpg, bmp, COVER_WIDTH, COVER_HEIGHT, true);
    }
    jpg.close();
    bmp.close();
    Storage.remove(jpgPath.c_str());
    if (!success) {
      LOG_ERR("SHADOW", "Failed to convert LibGen cover for %s", book.md5.c_str());
      Storage.remove(bmpPath.c_str());
      book.coverBmpPath.clear();
    }
  }
}

void ShadowLibraryActivity::loadVisibleCoverThumbnails() {
  if (resultCount == 0) return;
  const size_t pageItems = static_cast<size_t>(itemsPerPage());
  const size_t firstResult = (static_cast<size_t>(selectedIndex) / pageItems) * pageItems;
  nextCover = firstResult;
  lastCover = std::min(resultCount, firstResult + pageItems);
  coverDue = millis() + 800;
  pruneCoverCache();
  requestUpdate();
}

void ShadowLibraryActivity::checkAndConnectWifi() {
  if (WiFi.status() == WL_CONNECTED && WiFi.localIP() != IPAddress(0, 0, 0, 0)) {
    continueRequest();
    return;
  }
  launchWifiSelection();
}

void ShadowLibraryActivity::launchWifiSelection() {
  state = State::WIFI_SELECTION;
  requestUpdate();
  auto wifi = makeUniqueNoThrow<WifiSelectionActivity>(renderer, mappedInput);
  if (!wifi) {
    LOG_ERR("SHADOW", "OOM opening Wi-Fi selection");
    state = State::ERROR;
    errorMessage = tr(STR_MEMORY_ERROR);
    requestUpdate();
    return;
  }
  startActivityForResult(std::move(wifi), [this](const ActivityResult& result) {
    if (result.isCancelled) {
      state = State::ERROR;
      errorMessage = tr(STR_WIFI_CONN_FAILED);
      requestUpdate();
    } else {
      continueRequest();
    }
  });
}

void ShadowLibraryActivity::continueRequest() {
  if (!results) {
    results = makeUniqueNoThrow<ShadowLibraryBook[]>(MAX_SHADOW_LIBRARY_RESULTS);
    if (!results) {
      LOG_ERR("SHADOW", "OOM allocating search results on retry");
      state = State::ERROR;
      errorMessage = tr(STR_MEMORY_ERROR);
      requestUpdate();
      return;
    }
  }
  if (lastRequest == Request::Download && selectedIndex >= 0 && selectedIndex < static_cast<int>(resultCount))
    downloadBook(results[selectedIndex]);
  else if (lastRequest == Request::Search)
    performSearch(lastQuery.data());
  else
    launchSearch();
}

void ShadowLibraryActivity::launchSearch() {
  lastRequest = Request::None;
  consumeConfirm = true;
  state = State::SEARCH_INPUT;
  statusMessage = tr(STR_SHADOW_LIBRARY_SEARCH_HINT);
  requestUpdate();
  auto keyboard = makeUniqueNoThrow<KeyboardEntryActivity>(renderer, mappedInput, tr(STR_SHADOW_LIBRARY_SEARCH),
                                                           lastQuery.data(), 96, InputType::Text, 1);
  if (!keyboard) {
    LOG_ERR("SHADOW", "OOM opening search keyboard");
    state = State::ERROR;
    errorMessage = tr(STR_MEMORY_ERROR);
    requestUpdate();
    return;
  }
  startActivityForResult(std::move(keyboard), [this](const ActivityResult& result) {
    if (result.isCancelled) {
      onGoHome();
      return;
    }
    consumeConfirm = false;
    performSearch(std::get<KeyboardResult>(result.data).text);
  });
}

void ShadowLibraryActivity::performSearch(const std::string& query) {
  lastRequest = Request::Search;
  snprintf(lastQuery.data(), lastQuery.size(), "%s", query.c_str());
  downloadedPath.clear();
  completedIndex = -1;
  state = State::SEARCHING;
  statusMessage = tr(STR_LOADING);
  requestUpdateAndWait();
  resultCount = 0;
  selectedIndex = 0;
  if (!ShadowLibraryClient::search(query, results.get(), MAX_SHADOW_LIBRARY_RESULTS, resultCount)) {
    state = State::ERROR;
    // The client logs whether this was transport or parsing failure. Keep the
    // UI honest here: an empty result and a TLS/network failure are not the
    // same as a valid search with no matches.
    errorMessage = tr(STR_SHADOW_LIBRARY_SEARCH_FAILED);
  } else {
    state = State::BROWSING;
    // Show the text results immediately; cover downloads happen only for the
    // visible page so a slow thumbnail cannot hide the search result list.
    requestUpdateAndWait();
    loadVisibleCoverThumbnails();
    return;
  }
  requestUpdate();
}

void ShadowLibraryActivity::downloadBook(const ShadowLibraryBook& book) {
  lastRequest = Request::Download;
  errorMessage.clear();
  statusMessage = book.title;
  if (completedIndex == selectedIndex && !downloadedPath.empty() && Storage.exists(downloadedPath.c_str())) {
    state = State::COMPLETED;
    requestUpdate();
    return;
  }
  state = State::DOWNLOADING;
  downloadProgress = downloadTotal = 0;
  requestUpdate(true);

  std::string downloadUrl;
  if (!ShadowLibraryClient::resolveDownloadUrl(book, downloadUrl)) {
    state = State::ERROR;
    errorMessage = tr(STR_SHADOW_LIBRARY_NO_MIRROR);
    requestUpdate();
    return;
  }

  if (book.format != "epub") {
    state = State::ERROR;
    errorMessage = tr(STR_LIBGEN_SD_ERROR);
    requestUpdate();
    return;
  }
  std::string stem = StringUtils::sanitizeFilename(book.title);
  if (stem.empty()) stem = "libgen-book";
  const auto& directory = ShadowLibrarySettings::instance().downloadDirectory();
  const std::string prefix = directory == "/" ? "/" : directory + "/";
  std::string filename;
  for (unsigned suffix = 1; suffix <= 1000; ++suffix) {
    filename = prefix + stem;
    if (suffix > 1) filename += " (" + std::to_string(suffix) + ")";
    filename += ".epub";
    if (!Storage.exists(filename.c_str())) break;
    filename.clear();
  }
  if (filename.empty()) {
    LOG_ERR("SHADOW", "Could not allocate a unique LibGen destination filename");
    state = State::ERROR;
    errorMessage = tr(STR_LIBGEN_SD_ERROR);
    requestUpdate();
    return;
  }
  const std::string temporaryPath = filename + ".part";
  if (Storage.exists(temporaryPath.c_str()) && !Storage.remove(temporaryPath.c_str())) {
    LOG_ERR("SHADOW", "Could not remove stale partial download: %s", temporaryPath.c_str());
    state = State::ERROR;
    errorMessage = tr(STR_LIBGEN_SD_ERROR);
    requestUpdate();
    return;
  }
  bool cancelRequested = false;
  auto pollCancel = [this, &cancelRequested] {
    mappedInput.update();
    if (mappedInput.isPressed(MappedInputManager::Button::Back) ||
        mappedInput.wasPressed(MappedInputManager::Button::Back) ||
        mappedInput.wasReleased(MappedInputManager::Button::Back) ||
        IntegrationUi::tapped(mappedInput, renderer, MappedInputManager::Button::Back)) {
      cancelRequested = true;
    }
    return cancelRequested;
  };
  HttpDownloader::DownloadOptions options;
  options.shouldCancel = pollCancel;
  options.bufferSize = DOWNLOAD_BUFFER_SIZE;
  options.transport = HttpDownloader::Transport::WOLFSSL;
  options.checkFreeSpace = true;
  options.validate = EpubDownloadValidation::validate;
  const uint32_t transferStarted = millis();
  uint32_t lastRefresh = transferStarted;
  unsigned lastPercent = 101;
  size_t receivedBytes = 0;
  const auto result = HttpDownloader::downloadToFile(
      downloadUrl, temporaryPath,
      [this, &lastRefresh, &lastPercent, &receivedBytes](size_t downloaded, size_t total) {
        receivedBytes = downloaded;
        const uint32_t now = millis();
        const unsigned percent = total > 0 ? static_cast<unsigned>(static_cast<uint64_t>(downloaded) * 100 / total) : 0;
        const bool complete = total > 0 && downloaded >= total;
        if (!complete && lastPercent != 101 && (percent == lastPercent || now - lastRefresh < DOWNLOAD_REFRESH_MS)) {
          return;
        }
        lastRefresh = now;
        lastPercent = percent;
        {
          RenderLock lock;
          downloadProgress = downloaded;
          downloadTotal = total;
        }
        requestUpdate(true);
      },
      &cancelRequested, "", "", options);
  const uint32_t elapsed = millis() - transferStarted;
  LOG_INF("SHADOW", "Download result=%d bytes=%zu elapsed=%lu ms average=%llu B/s", static_cast<int>(result),
          receivedBytes, static_cast<unsigned long>(elapsed),
          static_cast<unsigned long long>(elapsed > 0 ? static_cast<uint64_t>(receivedBytes) * 1000 / elapsed : 0));

  if (result == HttpDownloader::OK && !Storage.rename(temporaryPath.c_str(), filename.c_str())) {
    LOG_ERR("SHADOW", "Download completed but could not publish %s", filename.c_str());
    Storage.remove(temporaryPath.c_str());
    state = State::ERROR;
    errorMessage = tr(STR_LIBGEN_SD_ERROR);
  } else if (result == HttpDownloader::OK) {
    clearBookCache(filename);
    downloadedPath = std::move(filename);
    completedIndex = selectedIndex;
    state = State::COMPLETED;
  } else if (result == HttpDownloader::ABORTED) {
    mappedInput.suppressNextBackRelease();
    state = State::BROWSING;
  } else {
    state = State::ERROR;
    errorMessage = result == HttpDownloader::INVALID_FILE         ? tr(STR_LIBGEN_INVALID_FILE)
                   : result == HttpDownloader::INSUFFICIENT_SPACE ? tr(STR_LIBGEN_NO_SPACE)
                   : result == HttpDownloader::FILE_ERROR         ? tr(STR_LIBGEN_SD_ERROR)
                                                                  : tr(STR_DOWNLOAD_FAILED);
  }
  requestUpdate();
}
