// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <functional>
#include <string>

// Text and path helpers shared by the mods for both games. No game data in here.
namespace mka {

// `pattern` may end in "*", which matches any ending.
bool movie_matches(const char* pattern, const std::string& movie);
// Position after the first match of the fragment, or npos. `number` receives
// the first number matched by "#".
size_t find_fragment(const std::string& path, const char* fragment, int* number = nullptr);
// Paths without the "_root." the game sometimes writes in front.
std::string canonical(const std::string& path);
// Replaces "[token]" by what `name` returns and adds the commas and spaces speech needs.
std::wstring replace_tokens(const std::wstring& text, const std::function<std::wstring(const std::wstring&)>& name);
// Removes markup and collapses whitespace.
std::wstring clean_text(const std::wstring& text);

}
