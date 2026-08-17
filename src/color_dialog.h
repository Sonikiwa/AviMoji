#pragma once
#include <windows.h>

// Returns true when the user presses OK and writes the chosen RGB color.
bool show_color_dialog(HWND owner, COLORREF& color);
