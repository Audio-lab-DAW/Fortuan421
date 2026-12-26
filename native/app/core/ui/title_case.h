// Title case for menu entries and headings (Ilja's pick CS2, 26 Dec 2026): every word takes a capital, except a short
// joining word that is neither first nor last. Only for the app's own words: never pass it a name the user typed.
// What stands in quotes is such a name and stays as it is.
#pragma once
#include <string>

namespace ui {

inline std::string titleCase(std::string s) {
  static const char* small[] = {"a", "an", "the", "and", "or", "of", "in", "on", "to", "at", "by", "for", "with", "as", "per"};
  bool quoted = false, first = true;
  for (size_t i = 0; i < s.size();) {
    if (s.compare(i, 3, "\xE2\x80\x9C") == 0) { quoted = true; i += 3; continue; }
    if (s.compare(i, 3, "\xE2\x80\x9D") == 0) { quoted = false; i += 3; continue; }
    if (s[i] == '"') { quoted = !quoted; ++i; continue; }
    if (s[i] == ' ') { ++i; continue; }
    size_t end = s.find(' ', i);
    if (end == std::string::npos) end = s.size();
    const std::string word = s.substr(i, end - i);
    bool joining = false;
    for (const char* w : small) joining = joining || word == w;
    const bool start = first || s[i] == '(';
    if (!quoted && (!joining || start || end == s.size())) {
      const size_t at = s[i] == '(' ? i + 1 : i;
      if (at < s.size() && s[at] >= 'a' && s[at] <= 'z') s[at] = static_cast<char>(s[at] - 'a' + 'A');
    }
    first = false;
    // a quote that opens or closes inside the word
    for (size_t k = i; k < end; ++k) {
      if (s.compare(k, 3, "\xE2\x80\x9C") == 0) quoted = true;
      else if (s.compare(k, 3, "\xE2\x80\x9D") == 0) quoted = false;
      else if (s[k] == '"') quoted = !quoted;
    }
    i = end;
  }
  return s;
}

}  // namespace ui
