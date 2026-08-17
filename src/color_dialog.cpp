#include "color_dialog.h"
#include <windowsx.h>
#include <algorithm>
#include <cmath>
#include <cwchar>

namespace {
constexpr wchar_t kClassName[] = L"AviMojiColorDialog";
constexpr int kHex = 2101, kRed = 2102, kGreen = 2103, kBlue = 2104;
constexpr int kOk = IDOK, kCancel = IDCANCEL;
constexpr int kWheelX = 198, kWheelY = 36, kWheelSize = 168;
constexpr int kSquareX = 236, kSquareY = 74, kSquareSize = 92;
constexpr int kPaletteX = 8, kPaletteY = 42, kCell = 24;
constexpr double kPi = 3.14159265358979323846;

struct State {
  HWND hwnd{}, owner{}, hex{}, red{}, green{}, blue{};
  COLORREF color{};
  double hue{}, saturation{}, value{};
  bool accepted{}, updating{}, dragging{};
  HBITMAP wheel_bitmap{}, square_bitmap{};
  double square_hue{-1};
};

COLORREF palette_color(int index) {
  static const COLORREF colors[32] = {
    RGB(255,255,255),RGB(224,224,224),RGB(128,128,128),RGB(48,48,48),
    RGB(255,0,0),RGB(255,96,112),RGB(144,0,0),RGB(72,16,16),
    RGB(255,255,0),RGB(255,255,128),RGB(128,128,0),RGB(64,64,0),
    RGB(0,255,0),RGB(112,255,128),RGB(0,128,0),RGB(0,64,0),
    RGB(0,224,224),RGB(128,240,240),RGB(0,128,128),RGB(0,64,64),
    RGB(0,0,255),RGB(128,144,255),RGB(0,0,128),RGB(16,16,72),
    RGB(255,0,224),RGB(240,128,224),RGB(128,0,112),RGB(64,0,56),
    RGB(0,0,0),RGB(192,192,192),RGB(96,96,96),RGB(32,32,32)};
  return colors[index];
}

COLORREF hsv_to_rgb(double h, double s, double v) {
  const double c = v * s, x = c * (1 - std::abs(std::fmod(h / 60.0, 2.0) - 1)), m = v - c;
  double r=0,g=0,b=0;
  if (h < 60) r=c,g=x; else if (h < 120) r=x,g=c; else if (h < 180) g=c,b=x;
  else if (h < 240) g=x,b=c; else if (h < 300) r=x,b=c; else r=c,b=x;
  return RGB(int((r+m)*255+.5), int((g+m)*255+.5), int((b+m)*255+.5));
}

void rgb_to_hsv(COLORREF c, double& h, double& s, double& v) {
  const double r=GetRValue(c)/255.0,g=GetGValue(c)/255.0,b=GetBValue(c)/255.0;
  const double hi=std::max({r,g,b}),lo=std::min({r,g,b}),d=hi-lo; v=hi; s=hi?d/hi:0;
  if (!d) h=0; else if (hi==r) h=60*std::fmod((g-b)/d+6,6); else if (hi==g) h=60*((b-r)/d+2); else h=60*((r-g)/d+4);
}

void set_fields(State* s) {
  s->updating=true; wchar_t text[16];
  std::swprintf(text,16,L"%02X%02X%02X",GetRValue(s->color),GetGValue(s->color),GetBValue(s->color)); SetWindowTextW(s->hex,text);
  std::swprintf(text,16,L"%u",GetRValue(s->color)); SetWindowTextW(s->red,text);
  std::swprintf(text,16,L"%u",GetGValue(s->color)); SetWindowTextW(s->green,text);
  std::swprintf(text,16,L"%u",GetBValue(s->color)); SetWindowTextW(s->blue,text);
  s->updating=false;
  RECT preview{116,42,185,113}, picker{kWheelX,kWheelY,kWheelX+kWheelSize,kWheelY+kWheelSize};
  InvalidateRect(s->hwnd,&preview,FALSE); InvalidateRect(s->hwnd,&picker,FALSE);
}

HBITMAP make_dib(int width, int height, void** pixels) {
  BITMAPINFO info{};
  info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  info.bmiHeader.biWidth = width;
  info.bmiHeader.biHeight = -height;
  info.bmiHeader.biPlanes = 1;
  info.bmiHeader.biBitCount = 32;
  info.bmiHeader.biCompression = BI_RGB;
  HDC dc = GetDC(nullptr);
  HBITMAP bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, pixels, nullptr, 0);
  ReleaseDC(nullptr, dc);
  return bitmap;
}

void ensure_bitmaps(State* s) {
  if (!s->wheel_bitmap) {
    void* raw{};
    s->wheel_bitmap = make_dib(kWheelSize, kWheelSize, &raw);
    auto* pixels = static_cast<DWORD*>(raw);
    const COLORREF background = GetSysColor(COLOR_BTNFACE);
    for (int y=0;y<kWheelSize;++y) for (int x=0;x<kWheelSize;++x) {
      const double dx=x-kWheelSize/2.0,dy=y-kWheelSize/2.0,d=sqrt(dx*dx+dy*dy);
      COLORREF c=background;
      if(d>=62&&d<=83){double h=atan2(dy,dx)*180/kPi+90;if(h<0)h+=360;c=hsv_to_rgb(h,1,1);}
      pixels[y*kWheelSize+x]=RGB(GetBValue(c),GetGValue(c),GetRValue(c));
    }
  }
  if (!s->square_bitmap || std::abs(s->square_hue-s->hue)>.01) {
    if (s->square_bitmap) DeleteObject(s->square_bitmap);
    void* raw{};
    s->square_bitmap=make_dib(kSquareSize,kSquareSize,&raw);
    auto* pixels=static_cast<DWORD*>(raw);
    for(int y=0;y<kSquareSize;++y) for(int x=0;x<kSquareSize;++x){COLORREF c=hsv_to_rgb(s->hue,x/double(kSquareSize-1),1-y/double(kSquareSize-1));pixels[y*kSquareSize+x]=RGB(GetBValue(c),GetGValue(c),GetRValue(c));}
    s->square_hue=s->hue;
  }
}

void set_color(State* s, COLORREF c) { s->color=c; rgb_to_hsv(c,s->hue,s->saturation,s->value); set_fields(s); }

void paint(State* s, HDC dc) {
  RECT client{}; GetClientRect(s->hwnd,&client); FillRect(dc,&client,(HBRUSH)(COLOR_BTNFACE+1));
  SetBkMode(dc,TRANSPARENT); TextOutW(dc,8,12,L"プリセット",5); TextOutW(dc,116,12,L"現在の色",5);
  for(int i=0;i<32;++i){ RECT r{kPaletteX+(i%4)*kCell,kPaletteY+(i/4)*kCell,kPaletteX+(i%4+1)*kCell-3,kPaletteY+(i/4+1)*kCell-3}; HBRUSH b=CreateSolidBrush(palette_color(i)); FillRect(dc,&r,b); DeleteObject(b); FrameRect(dc,&r,(HBRUSH)GetStockObject(GRAY_BRUSH)); }
  RECT preview{116,42,184,112}; HBRUSH pb=CreateSolidBrush(s->color); FillRect(dc,&preview,pb); DeleteObject(pb); FrameRect(dc,&preview,(HBRUSH)GetStockObject(BLACK_BRUSH));
  ensure_bitmaps(s);
  HDC memory=CreateCompatibleDC(dc); HGDIOBJ old=SelectObject(memory,s->wheel_bitmap);
  BitBlt(dc,kWheelX,kWheelY,kWheelSize,kWheelSize,memory,0,0,SRCCOPY);
  SelectObject(memory,s->square_bitmap); BitBlt(dc,kSquareX,kSquareY,kSquareSize,kSquareSize,memory,0,0,SRCCOPY);
  SelectObject(memory,old); DeleteDC(memory);
  HPEN pen=CreatePen(PS_SOLID,2,RGB(255,255,255)),old_pen=(HPEN)SelectObject(dc,pen);
  double a=(s->hue-90)*kPi/180,rad=73; Ellipse(dc,int(kWheelX+84+cos(a)*rad-3),int(kWheelY+84+sin(a)*rad-3),int(kWheelX+84+cos(a)*rad+4),int(kWheelY+84+sin(a)*rad+4));
  Ellipse(dc,int(kSquareX+s->saturation*(kSquareSize-1)-3),int(kSquareY+(1-s->value)*(kSquareSize-1)-3),int(kSquareX+s->saturation*(kSquareSize-1)+4),int(kSquareY+(1-s->value)*(kSquareSize-1)+4)); SelectObject(dc,old_pen); DeleteObject(pen);
}

void pointer(State* s,int x,int y){ double dx=x-(kWheelX+84),dy=y-(kWheelY+84),d=sqrt(dx*dx+dy*dy); if(d>=58){s->hue=atan2(dy,dx)*180/kPi+90;if(s->hue<0)s->hue+=360;} else {s->saturation=std::clamp((x-kSquareX)/double(kSquareSize-1),0.0,1.0);s->value=std::clamp(1-(y-kSquareY)/double(kSquareSize-1),0.0,1.0);} s->color=hsv_to_rgb(s->hue,s->saturation,s->value);set_fields(s);}

LRESULT CALLBACK proc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp){auto*s=(State*)GetWindowLongPtr(hwnd,GWLP_USERDATA);if(msg==WM_NCCREATE){s=(State*)((CREATESTRUCT*)lp)->lpCreateParams;SetWindowLongPtr(hwnd,GWLP_USERDATA,(LONG_PTR)s);s->hwnd=hwnd;}
  switch(msg){case WM_CREATE:{HFONT f=(HFONT)GetStockObject(DEFAULT_GUI_FONT);auto edit=[&](int id,int x,int y,int w){HWND h=CreateWindowExW(WS_EX_CLIENTEDGE,L"EDIT",L"",WS_CHILD|WS_VISIBLE|ES_AUTOHSCROLL,x,y,w,23,hwnd,(HMENU)(INT_PTR)id,nullptr,nullptr);SendMessage(h,WM_SETFONT,(WPARAM)f,TRUE);return h;};
    CreateWindowW(L"STATIC",L"R",WS_CHILD|WS_VISIBLE,116,126,16,20,hwnd,nullptr,nullptr,nullptr);s->red=edit(kRed,134,122,50);CreateWindowW(L"STATIC",L"G",WS_CHILD|WS_VISIBLE,116,154,16,20,hwnd,nullptr,nullptr,nullptr);s->green=edit(kGreen,134,150,50);CreateWindowW(L"STATIC",L"B",WS_CHILD|WS_VISIBLE,116,182,16,20,hwnd,nullptr,nullptr,nullptr);s->blue=edit(kBlue,134,178,50);CreateWindowW(L"STATIC",L"HEX",WS_CHILD|WS_VISIBLE,116,214,30,20,hwnd,nullptr,nullptr,nullptr);s->hex=edit(kHex,116,234,92);SendMessage(s->hex,EM_SETLIMITTEXT,6,0);
    HWND ok=CreateWindowW(L"BUTTON",L"OK",WS_CHILD|WS_VISIBLE|BS_DEFPUSHBUTTON,222,236,70,28,hwnd,(HMENU)kOk,nullptr,nullptr),cancel=CreateWindowW(L"BUTTON",L"キャンセル",WS_CHILD|WS_VISIBLE,298,236,78,28,hwnd,(HMENU)kCancel,nullptr,nullptr);SendMessage(ok,WM_SETFONT,(WPARAM)f,TRUE);SendMessage(cancel,WM_SETFONT,(WPARAM)f,TRUE);set_fields(s);return 0;}
  case WM_PAINT:{PAINTSTRUCT ps;HDC dc=BeginPaint(hwnd,&ps);paint(s,dc);EndPaint(hwnd,&ps);return 0;}case WM_LBUTTONDOWN:{int x=GET_X_LPARAM(lp),y=GET_Y_LPARAM(lp);if(x>=kPaletteX&&x<kPaletteX+4*kCell&&y>=kPaletteY&&y<kPaletteY+8*kCell){set_color(s,palette_color((y-kPaletteY)/kCell*4+(x-kPaletteX)/kCell));return 0;}s->dragging=true;SetCapture(hwnd);pointer(s,x,y);return 0;}case WM_MOUSEMOVE:if(s->dragging){pointer(s,GET_X_LPARAM(lp),GET_Y_LPARAM(lp));return 0;}break;case WM_LBUTTONUP:s->dragging=false;ReleaseCapture();return 0;
  case WM_COMMAND:if(LOWORD(wp)==kOk||LOWORD(wp)==kCancel){s->accepted=LOWORD(wp)==kOk;DestroyWindow(hwnd);return 0;}if(HIWORD(wp)==EN_CHANGE&&!s->updating){wchar_t t[16]{};if(LOWORD(wp)==kHex){GetWindowTextW(s->hex,t,16);wchar_t*e;unsigned long v=wcstoul(t,&e,16);if(wcslen(t)==6&&*e==0)set_color(s,RGB((v>>16)&255,(v>>8)&255,v&255));}else{GetWindowTextW((HWND)lp,t,16);int v=_wtoi(t);v=std::clamp(v,0,255);COLORREF c=s->color;if(LOWORD(wp)==kRed)c=RGB(v,GetGValue(c),GetBValue(c));if(LOWORD(wp)==kGreen)c=RGB(GetRValue(c),v,GetBValue(c));if(LOWORD(wp)==kBlue)c=RGB(GetRValue(c),GetGValue(c),v);set_color(s,c);}return 0;}break;case WM_CLOSE:s->accepted=false;DestroyWindow(hwnd);return 0;case WM_DESTROY:if(s->wheel_bitmap)DeleteObject(s->wheel_bitmap);if(s->square_bitmap)DeleteObject(s->square_bitmap);s->wheel_bitmap=s->square_bitmap=nullptr;return 0;}return DefWindowProcW(hwnd,msg,wp,lp);}
}

bool show_color_dialog(HWND owner,COLORREF& color){HINSTANCE inst{};GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,(LPCWSTR)&show_color_dialog,&inst);WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=inst;wc.lpszClassName=kClassName;wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hbrBackground=(HBRUSH)(COLOR_BTNFACE+1);RegisterClassW(&wc);State s{};s.owner=owner;s.color=color;rgb_to_hsv(color,s.hue,s.saturation,s.value);EnableWindow(owner,FALSE);HWND w=CreateWindowExW(WS_EX_DLGMODALFRAME,kClassName,L"色の選択",WS_CAPTION|WS_SYSMENU,CW_USEDEFAULT,CW_USEDEFAULT,400,310,owner,nullptr,inst,&s);ShowWindow(w,SW_SHOW);MSG m;while(IsWindow(w)&&GetMessageW(&m,nullptr,0,0)>0){if(!IsDialogMessageW(w,&m)){TranslateMessage(&m);DispatchMessageW(&m);}}EnableWindow(owner,TRUE);SetForegroundWindow(owner);if(s.accepted)color=s.color;return s.accepted;}
