#include "decorator.h"
#include <cassert>

int main() {
  assert(moji::color_tag(255, 0, 10) == L"<#ff000a>");
  assert(moji::font_tag(L"メイリオ") == L"<s,メイリオ>");
  assert(moji::font_tag(L"@ＭＳ ゴシック") == L"<s,ＭＳ ゴシック>");
  assert(moji::wrap(L"選択", L"<#ff0000>", L"<#>") ==
         L"<#ff0000>選択<#>");
  assert(moji::strip_paired_decorations(L"前<#ff0000>赤<#>後") == L"前赤後");
  assert(moji::strip_paired_decorations(L"<s,メイリオ>文字<s>") == L"文字");
  assert(moji::strip_paired_decorations(L"<#ff0000>閉じなし") ==
         L"<#ff0000>閉じなし");
  assert(moji::strip_paired_decorations(
             L"<#ff0000><s,メイリオ>赤字<s><#>") == L"赤字");
  assert(moji::active_font_before(L"前<s,メイリオ>途中") == L"メイリオ");
  assert(moji::active_font_before(L"<s64,游ゴシック,B>字") == L"游ゴシック");
  assert(moji::active_font_before(L"<s,メイリオ>字<s>後").empty());
}
