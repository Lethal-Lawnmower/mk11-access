// SPDX-License-Identifier: GPL-3.0-only
#include "paged_document.h"

#include <algorithm>
#include <cwctype>

#include "text.h"

namespace mka {
namespace {

constexpr uint32_t kPushMs = 250;        // the game scrolls all the time while the stick is held; a pause means a new push
constexpr uint32_t kHeldMs = 900;        // held: one part after the other
constexpr size_t kPart = 500, kLongest = 900;  // letters

bool has_word(const std::wstring& s) { return std::any_of(s.begin(), s.end(), [](wchar_t c) { return std::iswalnum(c); }); }

std::vector<std::wstring> paragraphs(const std::wstring& raw) {
    std::vector<std::wstring> out;
    std::wstring now;
    const auto end = [&] {
        if (const std::wstring text = clean_text(now); has_word(text)) out.push_back(text);
        now.clear();
    };
    for (size_t i = 0; i < raw.size(); ++i) {
        const bool tag = raw[i] == L'<' && (raw.compare(i + 1, 2, L"br") == 0 || raw.compare(i + 1, 2, L"BR") == 0 || raw.compare(i + 1, 2, L"/p") == 0 || raw.compare(i + 1, 2, L"/P") == 0);
        if (raw[i] == L'\n' || raw[i] == L'\r' || tag) end();
        if (raw[i] != L'\n' && raw[i] != L'\r') now += raw[i];
    }
    end();
    return out;
}

}  // namespace

std::vector<std::wstring> document_parts(const std::wstring& raw) {
    std::vector<std::wstring> out;
    std::wstring part;
    const auto end = [&] { if (!part.empty()) out.push_back(part); part.clear(); };
    for (std::wstring text : paragraphs(raw)) {
        if (!part.empty() && part.size() + text.size() > kLongest) end();
        while (text.size() > kLongest) {  // after a sentence, or else after a word
            size_t cut = text.rfind(L". ", kLongest);
            if (cut == std::wstring::npos || cut < kPart / 2) cut = text.rfind(L' ', kLongest);
            cut = cut == std::wstring::npos || !cut ? kLongest : cut + 1;
            out.push_back(text.substr(0, cut));
            text.erase(0, text.find_first_not_of(L' ', cut));
        }
        part += (part.empty() ? L"" : L" ") + text;
        if (part.size() >= kPart) end();
    }
    end();
    return out;
}

bool PagedDocument::set(const std::wstring& raw) {
    if (raw == raw_) return false;
    *this = {};
    raw_ = raw;
    parts_ = document_parts(raw);
    return true;
}

std::wstring PagedDocument::part() const {
    if (parts_.empty()) return {};
    const std::wstring place = std::to_wstring(at_ + 1) + L" of " + std::to_wstring(parts_.size());
    return (parts_.size() > 1 ? L"Part " + place + L". " : std::wstring()) + parts_[at_];
}

std::vector<std::wstring> PagedDocument::rest() const {
    if (parts_.empty()) return {};
    std::vector<std::wstring> out = {part()};
    out.insert(out.end(), parts_.begin() + at_ + 1, parts_.end());
    return out;
}

std::wstring PagedDocument::scrolled(bool down, uint32_t now) {
    const bool pushed = !scrolled_ || now - scrolled_ > kPushMs;
    scrolled_ = now;
    if (parts_.empty() || (!pushed && now - moved_ < kHeldMs)) return {};
    moved_ = now;
    if (down ? at_ + 1 >= parts_.size() : !at_) return !pushed ? L"" : down ? L"End of the document" : L"Start of the document";
    down ? ++at_ : --at_;
    return part();
}

}  // namespace mka
