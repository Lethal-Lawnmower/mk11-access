// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cstdint>
#include <string>
#include <vector>

// Licence agreements, terms and other legal texts, for both games. A game puts the whole document into one
// field and scrolls it by a line with the right stick. Here it is read in parts, and a push of the stick goes
// to the next or previous one.
namespace mka {

// A long text in parts of a few sentences.
std::vector<std::wstring> document_parts(const std::wstring& raw);

class PagedDocument {
public:
    // Returns false for the text it already has.
    bool set(const std::wstring& raw);
    void restart() { at_ = 0; }
    bool empty() const { return parts_.empty(); }
    // The current part, with "Part 2 of 9." in front if there are several.
    std::wstring part() const;
    // The current part and everything after it.
    std::vector<std::wstring> rest() const;
    // One scroll step of the game; they come all the time while the stick is held. Returns what to say, or "".
    std::wstring scrolled(bool down, uint32_t now);

private:
    std::wstring raw_;
    std::vector<std::wstring> parts_;
    size_t at_ = 0;
    uint32_t scrolled_ = 0, moved_ = 0;
};

}  // namespace mka
