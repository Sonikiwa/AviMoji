#pragma once
#include <windows.h>
#include <string>

bool show_font_dialog(HWND owner, const std::wstring& initial,
                      std::wstring& selected);
bool is_installed_font(const std::wstring& name);
