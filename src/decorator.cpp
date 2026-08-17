#include "decorator.h"
#include <cstdio>
#include <vector>

namespace moji {
std::wstring wrap(const std::wstring& text, const std::wstring& opening,
                  const std::wstring& closing) {
  return opening + text + closing;
}

std::wstring color_tag(unsigned red, unsigned green, unsigned blue) {
  wchar_t value[11]{};
  std::swprintf(value, sizeof(value) / sizeof(value[0]), L"<#%02x%02x%02x>",
                red & 255, green & 255, blue & 255);
  return value;
}

std::wstring font_tag(const std::wstring& face) {
  // A leading '@' is the Windows vertical-font variant.  ExEdit interprets it
  // as vertical writing too, so always use the corresponding normal face.
  const std::wstring normal_face = !face.empty() && face.front() == L'@'
                                       ? face.substr(1)
                                       : face;
  return L"<s," + normal_face + L">";
}

std::wstring strip_paired_decorations(const std::wstring& text) {
  struct Token { size_t begin, end; wchar_t type; bool closing; bool remove{}; };
  std::vector<Token> tokens;
  for (size_t pos = 0; pos < text.size();) {
    if (text[pos] != L'<' || pos + 2 >= text.size() ||
        (text[pos + 1] != L'#' && text[pos + 1] != L's')) {
      ++pos;
      continue;
    }
    const size_t end = text.find(L'>', pos + 2);
    if (end == std::wstring::npos) break;
    tokens.push_back({pos, end + 1, text[pos + 1], end == pos + 2});
    pos = end + 1;
  }

  std::vector<size_t> color_stack, font_stack;
  for (size_t index = 0; index < tokens.size(); ++index) {
    auto& token = tokens[index];
    auto& stack = token.type == L'#' ? color_stack : font_stack;
    if (!token.closing) {
      stack.push_back(index);
    } else if (!stack.empty()) {
      token.remove = true;
      tokens[stack.back()].remove = true;
      stack.pop_back();
    }
  }

  std::wstring result;
  size_t cursor = 0;
  for (const auto& token : tokens) {
    if (!token.remove) continue;
    result.append(text, cursor, token.begin - cursor);
    cursor = token.end;
  }
  result.append(text, cursor, std::wstring::npos);
  return result;
}

std::wstring active_font_before(const std::wstring& text) {
  std::wstring active;
  size_t pos = 0;
  while ((pos = text.find(L"<s", pos)) != std::wstring::npos) {
    const size_t end = text.find(L'>', pos + 2);
    if (end == std::wstring::npos) break;
    const std::wstring body = text.substr(pos + 2, end - pos - 2);
    if (body.empty()) {
      active.clear();
    } else {
      const size_t first = body.find(L',');
      if (first != std::wstring::npos) {
        const size_t second = body.find(L',', first + 1);
        const std::wstring face = body.substr(first + 1,
            second == std::wstring::npos ? std::wstring::npos : second - first - 1);
        if (!face.empty()) active = face;
      }
    }
    pos = end + 1;
  }
  return active;
}
}
