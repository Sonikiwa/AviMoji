#include "font_dialog.h"
#include <algorithm>
#include <set>
#include <vector>

namespace {
constexpr wchar_t kClassName[] = L"AviMojiFontDialog";
struct State {
  HWND hwnd{}, owner{}, list{};
  std::wstring initial, selected;
  std::vector<HFONT> preview_fonts;
  bool accepted{};
};

int CALLBACK collect_font(const LOGFONTW* font, const TEXTMETRICW*, DWORD,
                          LPARAM value) {
  if (font->lfFaceName[0] != L'@')
    reinterpret_cast<std::set<std::wstring>*>(value)->insert(font->lfFaceName);
  return TRUE;
}

std::vector<std::wstring> font_names() {
  std::set<std::wstring> names;
  HDC dc = GetDC(nullptr);
  LOGFONTW query{};
  query.lfCharSet = DEFAULT_CHARSET;
  EnumFontFamiliesExW(dc, &query, collect_font, reinterpret_cast<LPARAM>(&names), 0);
  ReleaseDC(nullptr, dc);
  return {names.begin(), names.end()};
}

LRESULT CALLBACK proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
  auto* state = reinterpret_cast<State*>(GetWindowLongPtr(hwnd, GWLP_USERDATA));
  if (message == WM_NCCREATE) {
    state = reinterpret_cast<State*>(reinterpret_cast<CREATESTRUCT*>(lparam)->lpCreateParams);
    state->hwnd = hwnd;
    SetWindowLongPtr(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(state));
  }
  switch (message) {
    case WM_CREATE: {
      HFONT gui = static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
      CreateWindowW(L"STATIC", L"フォント", WS_CHILD | WS_VISIBLE,
                    12, 12, 200, 20, hwnd, nullptr, nullptr, nullptr);
      state->list = CreateWindowExW(WS_EX_CLIENTEDGE, L"LISTBOX", L"",
          WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT |
          LBS_OWNERDRAWFIXED | LBS_HASSTRINGS,
          12, 34, 326, 320, hwnd, reinterpret_cast<HMENU>(3001), nullptr, nullptr);
      SendMessage(state->list, LB_SETITEMHEIGHT, 0, 30);
      for (const auto& name : font_names()) {
        SendMessageW(state->list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(name.c_str()));
        state->preview_fonts.push_back(CreateFontW(-20, 0, 0, 0, FW_NORMAL,
            FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
            CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE,
            name.c_str()));
      }
      const LRESULT index = SendMessageW(state->list, LB_FINDSTRINGEXACT, -1,
                                         reinterpret_cast<LPARAM>(state->initial.c_str()));
      if (index != LB_ERR) {
        SendMessage(state->list, LB_SETCURSEL, index, 0);
        SendMessage(state->list, LB_SETTOPINDEX, std::max<LRESULT>(0, index - 6), 0);
      } else if (SendMessage(state->list, LB_GETCOUNT, 0, 0) > 0) {
        SendMessage(state->list, LB_SETCURSEL, 0, 0);
      }
      HWND ok = CreateWindowW(L"BUTTON", L"OK", WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON,
          184, 364, 72, 28, hwnd, reinterpret_cast<HMENU>(IDOK), nullptr, nullptr);
      HWND cancel = CreateWindowW(L"BUTTON", L"キャンセル", WS_CHILD | WS_VISIBLE,
          264, 364, 74, 28, hwnd, reinterpret_cast<HMENU>(IDCANCEL), nullptr, nullptr);
      SendMessage(ok, WM_SETFONT, reinterpret_cast<WPARAM>(gui), TRUE);
      SendMessage(cancel, WM_SETFONT, reinterpret_cast<WPARAM>(gui), TRUE);
      SetFocus(state->list);
      return 0;
    }
    case WM_DRAWITEM: {
      const auto* item = reinterpret_cast<DRAWITEMSTRUCT*>(lparam);
      if (item->CtlID != 3001 || item->itemID == static_cast<UINT>(-1)) break;
      const bool selected = (item->itemState & ODS_SELECTED) != 0;
      SetTextColor(item->hDC, GetSysColor(selected ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT));
      SetBkColor(item->hDC, GetSysColor(selected ? COLOR_HIGHLIGHT : COLOR_WINDOW));
      ExtTextOutW(item->hDC, 0, 0, ETO_OPAQUE, &item->rcItem, nullptr, 0, nullptr);
      const LRESULT length = SendMessage(state->list, LB_GETTEXTLEN, item->itemID, 0);
      std::vector<wchar_t> text(static_cast<size_t>(length) + 1);
      SendMessageW(state->list, LB_GETTEXT, item->itemID,
                   reinterpret_cast<LPARAM>(text.data()));
      HFONT font = item->itemID < state->preview_fonts.size()
                       ? state->preview_fonts[item->itemID]
                       : static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
      HGDIOBJ old = SelectObject(item->hDC, font);
      RECT text_rect = item->rcItem;
      text_rect.left += 6;
      DrawTextW(item->hDC, text.data(), -1, &text_rect,
                DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
      SelectObject(item->hDC, old);
      if (item->itemState & ODS_FOCUS) DrawFocusRect(item->hDC, &item->rcItem);
      return TRUE;
    }
    case WM_COMMAND:
      if (LOWORD(wparam) == IDOK ||
          (LOWORD(wparam) == 3001 && HIWORD(wparam) == LBN_DBLCLK)) {
        const LRESULT index = SendMessage(state->list, LB_GETCURSEL, 0, 0);
        if (index != LB_ERR) {
          const LRESULT length = SendMessage(state->list, LB_GETTEXTLEN, index, 0);
          std::vector<wchar_t> text(static_cast<size_t>(length) + 1);
          SendMessageW(state->list, LB_GETTEXT, index, reinterpret_cast<LPARAM>(text.data()));
          state->selected = text.data();
          state->accepted = true;
          DestroyWindow(hwnd);
        }
        return 0;
      }
      if (LOWORD(wparam) == IDCANCEL) { DestroyWindow(hwnd); return 0; }
      break;
    case WM_CLOSE:
      DestroyWindow(hwnd);
      return 0;
    case WM_DESTROY:
      for (HFONT font : state->preview_fonts) DeleteObject(font);
      state->preview_fonts.clear();
      return 0;
  }
  return DefWindowProcW(hwnd, message, wparam, lparam);
}
}

bool is_installed_font(const std::wstring& name) {
  if (name.empty()) return false;
  const std::wstring normal = name.front() == L'@' ? name.substr(1) : name;
  const auto names = font_names();
  return std::find(names.begin(), names.end(), normal) != names.end();
}

bool show_font_dialog(HWND owner, const std::wstring& initial, std::wstring& selected) {
  HINSTANCE instance{};
  GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                    GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                    reinterpret_cast<LPCWSTR>(&show_font_dialog), &instance);
  WNDCLASSW cls{};
  cls.lpfnWndProc = proc;
  cls.hInstance = instance;
  cls.lpszClassName = kClassName;
  cls.hCursor = LoadCursor(nullptr, IDC_ARROW);
  cls.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
  RegisterClassW(&cls);
  State state{};
  state.owner = owner;
  state.initial = !initial.empty() && initial.front() == L'@' ? initial.substr(1) : initial;
  EnableWindow(owner, FALSE);
  HWND dialog = CreateWindowExW(WS_EX_DLGMODALFRAME, kClassName, L"フォントの選択",
      WS_CAPTION | WS_SYSMENU, CW_USEDEFAULT, CW_USEDEFAULT, 366, 434,
      owner, nullptr, instance, &state);
  ShowWindow(dialog, SW_SHOW);
  MSG message;
  while (IsWindow(dialog) && GetMessageW(&message, nullptr, 0, 0) > 0) {
    if (!IsDialogMessageW(dialog, &message)) {
      TranslateMessage(&message);
      DispatchMessageW(&message);
    }
  }
  EnableWindow(owner, TRUE);
  SetForegroundWindow(owner);
  if (state.accepted) selected = state.selected;
  return state.accepted;
}
