#pragma once
#include "MappedInputManager.h"
#include "UITheme.h"

// Common integration-screen geometry and controls. Reuses the firmware's
// header, themed hints and touch action components; owns no heap buffers.
namespace IntegrationUi {
Rect safeArea(const GfxRenderer& renderer);
Rect headerRect(const GfxRenderer& renderer, const MappedInputManager& input);
int contentBottom(const GfxRenderer& renderer, const MappedInputManager& input, bool touchActions = false);
void header(GfxRenderer& renderer, MappedInputManager& input, const char* title, bool reader = false,
            bool backEnabled = true);
void actions(GfxRenderer& renderer, MappedInputManager& input, const char* back, const char* confirm = "",
             const char* previous = "", const char* next = "", bool touchBackAction = false);
bool tapped(const MappedInputManager& input, const GfxRenderer& renderer, MappedInputManager::Button button);
}  // namespace IntegrationUi
