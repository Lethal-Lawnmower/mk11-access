// SPDX-License-Identifier: GPL-3.0-only
#include "text.h"

#include <cstring>
#include <cwctype>

namespace mka {

// The game does not care about capital letters in these names; it opens "ui_ps_ladder" from the file ui_ps_Ladder.
static bool same_letters(const char* a, const char* b, size_t size) {
    const auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; };
    for (size_t i = 0; i < size; ++i)
        if (lower(a[i]) != lower(b[i])) return false;
    return true;
}

bool movie_matches(const char* pattern, const std::string& movie) {
    const size_t size = std::strlen(pattern);
    if (size && pattern[size - 1] == '*') return movie.size() >= size - 1 && same_letters(pattern, movie.c_str(), size - 1);
    return movie.size() == size && same_letters(pattern, movie.c_str(), size);
}

size_t find_fragment(const std::string& path, const char* fragment, int* number) {
    const auto digit = [](char c) { return c >= '0' && c <= '9'; };
    for (size_t start = 0; start < path.size(); ++start) {
        if (start && path[start - 1] != '.') continue;  // fragments begin at a clip name
        size_t at = start;
        int value = -1;
        const char* f = fragment;
        for (; *f; ++f) {
            if (*f == '#') {
                if (at >= path.size() || !digit(path[at])) break;
                int n = 0;
                while (at < path.size() && digit(path[at])) n = n * 10 + (path[at++] - '0');
                if (value < 0) value = n;
            } else if (at < path.size() && path[at] == *f) {
                ++at;
            } else {
                break;
            }
        }
        if (*f) continue;
        if (number) *number = value;
        return at;
    }
    return std::string::npos;
}

std::string canonical(const std::string& path) { return path.compare(0, 6, "_root.") == 0 ? path.substr(6) : path; }

std::wstring replace_tokens(const std::wstring& text, const std::function<std::wstring(const std::wstring&)>& name) {
    std::wstring out;
    for (size_t i = 0; i < text.size(); ++i) {
        size_t end = text[i] == L'[' ? text.find(L']', i) : std::wstring::npos;
        if (end == std::wstring::npos) { out += text[i]; continue; }
        if (text.compare(i, 7, L"[Key_]]") == 0) ++end;
        const std::wstring token = text.substr(i + 1, end - i - 1);
        std::wstring word = name(token);
        if (token == L",") {
            while (!out.empty() && (out.back() == L' ' || out.back() == L',')) out.pop_back();
            word = L", ";
        } else if (token == L"+" || token == L"-") {
            while (!out.empty() && (out.back() == L' ' || out.back() == L',')) out.pop_back();
            word = L" " + word + L" ";
        } else if (end + 1 < text.size() && text[end + 1] == L'[') {
            word += L", ";
        } else if (end + 1 < text.size() && std::iswalnum(text[end + 1])) {
            word += L' ';
        }
        out += word;
        i = end;
    }
    return out;
}

std::wstring clean_text(const std::wstring& text) {
    std::wstring out;
    bool space = false;
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == L'<') {
            const size_t end = text.find(L'>', i);
            const bool tag = i + 1 < text.size() && (std::iswalpha(text[i + 1]) || text[i + 1] == L'/');
            if (tag && end != std::wstring::npos) { i = end; space = true; continue; }
        }
        // Private-use characters are button pictures in the game's fonts.
        if (std::iswspace(text[i]) || text[i] < 32 || (text[i] >= 0xE000 && text[i] <= 0xF8FF)) { space = true; continue; }
        if (space && !out.empty()) out += L' ';
        space = false;
        if (text[i] == 0x221E) out += L"unlimited";  // the opponents of an endless tower
        else out += text[i];
    }
    return out;
}

}  // namespace mka
