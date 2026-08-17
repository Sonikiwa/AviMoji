#pragma once
#include <string>

namespace moji {
std::wstring wrap(const std::wstring& text, const std::wstring& opening,
                  const std::wstring& closing);
std::wstring color_tag(unsigned red, unsigned green, unsigned blue);
std::wstring font_tag(const std::wstring& face);
std::wstring strip_paired_decorations(const std::wstring& text);
std::wstring active_font_before(const std::wstring& text);
}
