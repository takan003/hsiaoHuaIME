#pragma once

#include <windows.h>

namespace HsiaoHua {

constexpr UINT kMenuSettings = 1;
constexpr UINT kMenuAbout = 2;

void ShowInputModeMenu(POINT pt);
void HandleInputModeMenuCommand(UINT id);
void ShowSettingsWindow();
void ShowAboutWindow();

}  // namespace HsiaoHua
