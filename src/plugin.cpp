#include <windows.h>
#include <commctrl.h>
#include <richedit.h>
#include <algorithm>
#include <string>
#include <vector>
#include "filter.h"
#include "decorator.h"
#include "color_dialog.h"
#include "font_dialog.h"

namespace {
constexpr UINT kEditorMessageTimeoutMilliseconds = 10;
constexpr int kColorButton = 1001;
constexpr int kFontButton = 1002;
constexpr int kResetButton = 1003;
constexpr int kSizeButton = 1004;
HWND g_editor = nullptr;
HWND g_size_edit = nullptr;
DWORD g_selection_start = 0;
DWORD g_selection_end = 0;
COLORREF g_last_color = RGB(255, 0, 0);
HWINEVENTHOOK g_editor_event_hook = nullptr;
HWINEVENTHOOK g_capture_event_hook = nullptr;

struct FontComboSearch { std::wstring face; };
BOOL CALLBACK find_font_combo(HWND child, LPARAM value) {
  if(!IsWindowVisible(child)) return TRUE;
  wchar_t face[LF_FACESIZE]{}; GetWindowTextW(child,face,LF_FACESIZE);
  if(is_installed_font(face)) {
    reinterpret_cast<FontComboSearch*>(value)->face=face;
    return FALSE;
  }
  return TRUE;
}

bool is_text_editor(HWND hwnd) {
  if (!hwnd || !IsWindow(hwnd) || !IsWindowVisible(hwnd)) return false;
  wchar_t name[64]{};
  GetClassNameW(hwnd, name, 64);
  const bool edit = lstrcmpiW(name, L"Edit") == 0 ||
                    wcsstr(name, L"RichEdit") != nullptr ||
                    wcsstr(name, L"RICHEDIT") != nullptr;
  return edit && ((GetWindowLongPtr(hwnd, GWL_STYLE) & ES_MULTILINE) != 0);
}

void remember_editor(HWND candidate = nullptr) {
  if (!candidate) {
    GUITHREADINFO info{sizeof(info)};
    if (!GetGUIThreadInfo(0, &info)) return;
    candidate = info.hwndFocus;
  }
  if (!is_text_editor(candidate)) return;
  DWORD pid = 0;
  GetWindowThreadProcessId(candidate, &pid);
  if (pid != GetCurrentProcessId()) return;
  DWORD start = 0, end = 0;
  DWORD_PTR ignored = 0;
  if (!SendMessageTimeoutW(candidate, EM_GETSEL,
                           reinterpret_cast<WPARAM>(&start),
                           reinterpret_cast<LPARAM>(&end),
                           SMTO_ABORTIFHUNG | SMTO_BLOCK,
                           kEditorMessageTimeoutMilliseconds, &ignored)) {
    return;
  }
  g_editor = candidate;
  g_selection_start = start;
  g_selection_end = end;
}

void CALLBACK editor_event(HWINEVENTHOOK, DWORD event, HWND hwnd, LONG object_id,
                           LONG, DWORD, DWORD) {
  if (!hwnd) return;
  if (event == EVENT_SYSTEM_CAPTUREEND || event == EVENT_OBJECT_FOCUS ||
      event == EVENT_OBJECT_TEXTSELECTIONCHANGED) {
    // Native Edit/RichEdit controls report their selection as a client object.
    // Some older controls report OBJID_WINDOW on capture end, so accept both.
    if (object_id == OBJID_CLIENT || object_id == OBJID_WINDOW ||
        event == EVENT_SYSTEM_CAPTUREEND) {
      remember_editor(hwnd);
    }
  }
}

void start_editor_events() {
  const DWORD pid = GetCurrentProcessId();
  g_editor_event_hook = SetWinEventHook(
      EVENT_OBJECT_FOCUS, EVENT_OBJECT_TEXTSELECTIONCHANGED, nullptr,
      editor_event, pid, 0, WINEVENT_OUTOFCONTEXT);
  g_capture_event_hook = SetWinEventHook(
      EVENT_SYSTEM_CAPTUREEND, EVENT_SYSTEM_CAPTUREEND, nullptr,
      editor_event, pid, 0, WINEVENT_OUTOFCONTEXT);
}

void stop_editor_events() {
  if (g_editor_event_hook) UnhookWinEvent(g_editor_event_hook);
  if (g_capture_event_hook) UnhookWinEvent(g_capture_event_hook);
  g_editor_event_hook = g_capture_event_hook = nullptr;
}

LRESULT CALLBACK capture_selection_before_focus(HWND hwnd, UINT message,
                                                WPARAM wparam, LPARAM lparam,
                                                UINT_PTR subclass_id,
                                                DWORD_PTR) {
  // WM_LBUTTONDOWN arrives before the standard button/edit control changes
  // keyboard focus, so the ExEdit text selection can be captured on demand.
  // This avoids a background timer entirely while AviUtl is playing.
  if (message == WM_LBUTTONDOWN) remember_editor();
  if (message == WM_NCDESTROY) {
    RemoveWindowSubclass(hwnd, capture_selection_before_focus, subclass_id);
  }
  return DefSubclassProc(hwnd, message, wparam, lparam);
}

void capture_selection_on_click(HWND control, UINT_PTR id) {
  SetWindowSubclass(control, capture_selection_before_focus, id, 0);
}

bool restore_selection() {
  if (!is_text_editor(g_editor) || g_selection_start == g_selection_end) {
    MessageBeep(MB_ICONWARNING);
    MessageBoxW(nullptr, L"拡張編集のテキスト欄で、装飾する文字をドラッグ選択してください。",
                L"AviMoji Decorator", MB_OK | MB_ICONINFORMATION);
    return false;
  }
  SendMessage(g_editor, EM_SETSEL, g_selection_start, g_selection_end);
  return true;
}

std::wstring selected_unicode_text() {
  const LRESULT length = SendMessageW(g_editor, WM_GETTEXTLENGTH, 0, 0);
  std::vector<wchar_t> buffer(static_cast<size_t>(length) + 1);
  GetWindowTextW(g_editor, buffer.data(), static_cast<int>(buffer.size()));
  const size_t start = std::min<size_t>(g_selection_start, static_cast<size_t>(length));
  const size_t end = std::min<size_t>(g_selection_end, static_cast<size_t>(length));
  return std::wstring(buffer.data() + start, buffer.data() + end);
}

std::string wide_to_ansi(const std::wstring& value) {
  const int size = WideCharToMultiByte(CP_ACP, 0, value.c_str(), -1, nullptr, 0,
                                       nullptr, nullptr);
  std::string result(static_cast<size_t>(size), '\0');
  WideCharToMultiByte(CP_ACP, 0, value.c_str(), -1, result.data(), size, nullptr,
                      nullptr);
  return result;
}

std::wstring ansi_to_wide(const char* data, int length) {
  const int size=MultiByteToWideChar(CP_ACP,0,data,length,nullptr,0);
  std::wstring result(static_cast<size_t>(size),L'\0');
  MultiByteToWideChar(CP_ACP,0,data,length,result.data(),size);
  return result;
}

std::wstring selected_text() {
  if (IsWindowUnicode(g_editor)) return selected_unicode_text();
  const int length=GetWindowTextLengthA(g_editor);
  std::vector<char> buffer(static_cast<size_t>(length)+1);
  GetWindowTextA(g_editor,buffer.data(),static_cast<int>(buffer.size()));
  const size_t start=std::min<size_t>(g_selection_start,length);
  const size_t end=std::min<size_t>(g_selection_end,length);
  return ansi_to_wide(buffer.data()+start,static_cast<int>(end-start));
}

std::wstring font_at_selection() {
  std::wstring prefix;
  if (IsWindowUnicode(g_editor)) {
    const int length=GetWindowTextLengthW(g_editor); std::vector<wchar_t> text(length+1);
    GetWindowTextW(g_editor,text.data(),length+1);
    prefix.assign(text.data(),text.data()+std::min<size_t>(g_selection_start,length));
  } else {
    const int length=GetWindowTextLengthA(g_editor); std::vector<char> text(length+1);
    GetWindowTextA(g_editor,text.data(),length+1);
    prefix=ansi_to_wide(text.data(),static_cast<int>(std::min<size_t>(g_selection_start,length)));
  }
  std::wstring tagged=moji::active_font_before(prefix);
  if(!tagged.empty()) return tagged;

  FontComboSearch search;
  HWND root=GetAncestor(g_editor,GA_ROOT);
  EnumChildWindows(root,find_font_combo,reinterpret_cast<LPARAM>(&search));
  return search.face;
}

void replace_selection(const std::wstring& opening, const std::wstring& closing) {
  if (!restore_selection()) return;
  if (IsWindowUnicode(g_editor)) {
    const std::wstring replacement = moji::wrap(selected_unicode_text(), opening, closing);
    SendMessageW(g_editor, EM_REPLACESEL, TRUE,
                 reinterpret_cast<LPARAM>(replacement.c_str()));
  } else {
    const int length = GetWindowTextLengthA(g_editor);
    std::vector<char> buffer(static_cast<size_t>(length) + 1);
    GetWindowTextA(g_editor, buffer.data(), static_cast<int>(buffer.size()));
    const size_t start = std::min<size_t>(g_selection_start, static_cast<size_t>(length));
    const size_t end = std::min<size_t>(g_selection_end, static_cast<size_t>(length));
    const std::string selected(buffer.data() + start, buffer.data() + end);
    const std::string replacement = wide_to_ansi(opening) + selected + wide_to_ansi(closing);
    SendMessageA(g_editor, EM_REPLACESEL, TRUE,
                 reinterpret_cast<LPARAM>(replacement.c_str()));
  }
  SetFocus(g_editor);
  g_selection_start = g_selection_end = 0;
}

void remove_decorations() {
  if (!restore_selection()) return;
  if (IsWindowUnicode(g_editor)) {
    const std::wstring replacement =
        moji::strip_paired_decorations(selected_unicode_text());
    SendMessageW(g_editor, EM_REPLACESEL, TRUE,
                 reinterpret_cast<LPARAM>(replacement.c_str()));
  } else {
    const int length = GetWindowTextLengthA(g_editor);
    std::vector<char> buffer(static_cast<size_t>(length) + 1);
    GetWindowTextA(g_editor, buffer.data(), static_cast<int>(buffer.size()));
    const size_t start = std::min<size_t>(g_selection_start, length);
    const size_t end = std::min<size_t>(g_selection_end, length);
    const std::string selected(buffer.data() + start, buffer.data() + end);
    const int wide_length = MultiByteToWideChar(CP_ACP, 0, selected.data(),
                                                static_cast<int>(selected.size()), nullptr, 0);
    std::wstring wide(static_cast<size_t>(wide_length), L'\0');
    MultiByteToWideChar(CP_ACP, 0, selected.data(), static_cast<int>(selected.size()),
                        wide.data(), wide_length);
    const std::string replacement =
        wide_to_ansi(moji::strip_paired_decorations(wide));
    SendMessageA(g_editor, EM_REPLACESEL, TRUE,
                 reinterpret_cast<LPARAM>(replacement.c_str()));
  }
  SetFocus(g_editor);
  g_selection_start = g_selection_end = 0;
}

void choose_color(HWND owner) {
  if (show_color_dialog(owner, g_last_color))
    replace_selection(moji::color_tag(GetRValue(g_last_color), GetGValue(g_last_color),
                                      GetBValue(g_last_color)), L"<#>");
}

void apply_size(HWND owner) {
  wchar_t value[16]{};
  GetWindowTextW(g_size_edit, value, 16);
  wchar_t* end = nullptr;
  const long size = wcstol(value, &end, 10);
  if (!value[0] || *end != L'\0' || size < 1 || size > 1000) {
    MessageBoxW(owner, L"文字サイズを1～1000の整数で入力してください。",
                L"AviMoji Decorator", MB_OK | MB_ICONWARNING);
    return;
  }
  replace_selection(L"<s" + std::to_wstring(size) + L">", L"<s>");
}

void choose_font(HWND owner) {
  const std::wstring current=font_at_selection();
  std::wstring selected;
  if (show_font_dialog(owner, current, selected))
    replace_selection(moji::font_tag(selected), L"<s>");
}

void apply_gui_font(HWND control) {
  SendMessage(control, WM_SETFONT,
              reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)), TRUE);
}

void make_button(HWND parent, int id, const wchar_t* text, int x, int y, int width) {
  HWND button=CreateWindowW(L"BUTTON", text, WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                x, y, width, 28, parent,
                reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), nullptr, nullptr);
  apply_gui_font(button);
  capture_selection_on_click(button, static_cast<UINT_PTR>(id));
}
}

BOOL func_WndProc(HWND hwnd, UINT message, WPARAM wparam, LPARAM, void*, FILTER*) {
  switch (message) {
    case WM_FILTER_INIT: {
      make_button(hwnd,kColorButton,L"\u6587\u5b57\u8272...",8,10,76);
      make_button(hwnd,kFontButton,L"\u30d5\u30a9\u30f3\u30c8...",90,10,84);
      make_button(hwnd,kResetButton,L"\u88c5\u98fe\u89e3\u9664",180,10,84);
      HWND size_label=CreateWindowW(L"STATIC",L"\u30b5\u30a4\u30ba",WS_CHILD|WS_VISIBLE,
                                    10,51,44,20,hwnd,nullptr,nullptr,nullptr);
      g_size_edit=CreateWindowExW(WS_EX_CLIENTEDGE,L"EDIT",L"64",
          WS_CHILD|WS_VISIBLE|ES_NUMBER|ES_CENTER|ES_AUTOHSCROLL,
          58,47,50,24,hwnd,nullptr,nullptr,nullptr);
      capture_selection_on_click(g_size_edit, kSizeButton + 1);
      make_button(hwnd,kSizeButton,L"\u9069\u7528",114,45,62);
      HWND help=CreateWindowW(L"STATIC",L"\u30c6\u30ad\u30b9\u30c8\u6b04\u3067\u6587\u5b57\u3092\u9078\u629e\u3057\u3066\u304b\u3089\u64cd\u4f5c\u3057\u307e\u3059",
          WS_CHILD|WS_VISIBLE,10,82,305,20,hwnd,nullptr,nullptr,nullptr);
      apply_gui_font(size_label); apply_gui_font(g_size_edit); apply_gui_font(help);
      start_editor_events();
      return TRUE;
    }
    case WM_FILTER_EXIT:
      stop_editor_events();
      return TRUE;
    case WM_COMMAND:
      switch (LOWORD(wparam)) {
        case kColorButton: choose_color(hwnd); break;
        case kFontButton: choose_font(hwnd); break;
        case kResetButton: remove_decorations(); break;
        case kSizeButton: apply_size(hwnd); break;
      }
      return TRUE;
  }
  return FALSE;
}

FILTER_DLL filter = [] {
  FILTER_DLL value{};
  // Do not mark this UI helper as ALWAYS_ACTIVE.  AviUtl must never include it
  // in the video processing chain merely because the .auf was loaded.
  value.flag = FILTER_FLAG_WINDOW_SIZE | FILTER_FLAG_EX_INFORMATION;
  value.x = 330 | FILTER_WINDOW_SIZE_CLIENT;
  value.y = 112 | FILTER_WINDOW_SIZE_CLIENT;
  value.name = const_cast<char*>("AviMoji Decorator");
  // AviMoji Decorator is an editor UI helper, not an image filter.  Leaving a
  // no-op func_proc registered while ALWAYS_ACTIVE is set makes AviUtl put the
  // plugin in the processing path for every playback frame.  A null callback
  // keeps the window permanently available without touching video playback.
  value.func_proc = nullptr;
  value.func_WndProc = func_WndProc;
  value.information =
      const_cast<char*>("AviMoji Decorator 1.1.0 - partial text styling helper");
  return value;
}();

extern "C" __declspec(dllexport) FILTER_DLL* __stdcall GetFilterTable() {
  return &filter;
}
