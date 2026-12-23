#pragma once

#include <windows.h>

#include <string>

namespace HsiaoHua {

constexpr UINT kMenuSettings = 1;
constexpr UINT kMenuAbout = 2;

void ShowInputModeMenu(POINT pt);
void HandleInputModeMenuCommand(UINT id);
void ShowSettingsWindow();
void ShowAboutWindow();
void ShowModeToast(const std::wstring& text);
void HideModeToast();

}  // namespace HsiaoHua
