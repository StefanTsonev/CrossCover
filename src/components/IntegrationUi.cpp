#include "IntegrationUi.h"

#include <GfxRenderer.h>

#include <algorithm>

#include "TouchActionButtons.h"
#include "TouchHeaderBackButton.h"
#include "TouchRegistry.h"
#include "UIScale.h"

namespace IntegrationUi {
Rect safeArea(const GfxRenderer& renderer) {
  auto safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  int top, right, bottom, left;
  renderer.getOrientedViewableTRBL(&top, &right, &bottom, &left);
  const int x = std::max(safe.x, left), y = std::max(safe.y, top);
  return Rect{x, y, std::max(0, std::min(safe.x + safe.width, renderer.getScreenWidth() - right) - x),
              std::max(0, std::min(safe.y + safe.height, renderer.getScreenHeight() - bottom) - y)};
}

Rect headerRect(const GfxRenderer& renderer, const MappedInputManager& input) {
  const auto safe = safeArea(renderer);
  const auto& metrics = UITheme::getInstance().getMetrics();
  return Rect{safe.x, safe.y + metrics.topPadding, safe.width, TouchHeaderBackButton::height(metrics, input)};
}

int contentBottom(const GfxRenderer& renderer, const MappedInputManager& input, bool touchActions) {
  const auto safe = safeArea(renderer);
  const auto& metrics = UITheme::getInstance().getMetrics();
  return safe.y + safe.height - metrics.verticalSpacing -
         (input.hasTouchHardware() && touchActions ? TouchActionButtons::kDefaultHeight + metrics.verticalSpacing : 0);
}

void header(GfxRenderer& renderer, MappedInputManager& input, const char* title, bool reader, bool backEnabled) {
  const auto rect = headerRect(renderer, input);
  if (input.hasTouchHardware() && backEnabled)
    TouchHeaderBackButton::draw(renderer, rect, title, reader);
  else
    GUI.drawHeader(renderer, rect, title, nullptr, reader);
}

void actions(GfxRenderer& renderer, MappedInputManager& input, const char* back, const char* confirm,
             const char* previous, const char* next, bool touchBackAction) {
  if (!input.hasTouchHardware()) {
    const auto labels = input.mapLabels(back, confirm, previous, next);
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4, true);
    return;
  }
  const char* labels[4] = {};
  MappedInputManager::Button buttons[4] = {};
  uint8_t count = 0;
  const auto append = [&](const char* label, MappedInputManager::Button button) {
    if (label && label[0]) {
      labels[count] = label;
      buttons[count++] = button;
    }
  };
  if (touchBackAction) append(back, MappedInputManager::Button::Back);
  const int primary = confirm && confirm[0] ? count : -1;
  append(confirm, MappedInputManager::Button::Confirm);
  append(previous, MappedInputManager::Button::Up);
  append(next, MappedInputManager::Button::Down);
  if (!count) return;
  const auto safe = safeArea(renderer);
  const auto& metrics = UITheme::getInstance().getMetrics();
  const Rect footer{safe.x + metrics.contentSidePadding, safe.y + safe.height - TouchActionButtons::kDefaultHeight,
                    safe.width - 2 * metrics.contentSidePadding, TouchActionButtons::kDefaultHeight};
  const auto layout = TouchActionButtons::horizontal(footer, count);
  TouchActionButtons::draw(renderer, layout, labels, primary, -1, uiScaleSpec().bodyFontId);
  for (uint8_t i = 0; i < count; ++i)
    TouchRegistry::getInstance().add(layout.buttons[i], 100 + static_cast<int>(buttons[i]), TouchRegistry::Button);
}

bool tapped(const MappedInputManager& input, const GfxRenderer& renderer, MappedInputManager::Button button) {
  if (!input.hasTouch()) return false;
  if (button == MappedInputManager::Button::Back &&
      TouchHeaderBackButton::wasTapped(input, headerRect(renderer, input)))
    return true;
  int x = 0, y = 0, id = -1;
  return input.wasScreenTapped(x, y) && TouchRegistry::getInstance().hitTest(x, y, TouchRegistry::Button, id) &&
         id == 100 + static_cast<int>(button);
}
}  // namespace IntegrationUi
