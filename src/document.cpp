// SPDX-License-Identifier: GPL-3.0-only
// The licence agreement and other legal documents; paged_document.h has the reading in parts.
#include "reader.h"

#include "paths.h"

namespace mka {
namespace {

constexpr uint32_t kOpenMs = 400;        // after title, instructions and button help
const std::string kWindow = "LegalDocViewer.TextWindow", kDocument = kWindow + ".AgreementText.Text";

}  // namespace

void Reader::document_text(const Movie& m, const std::string& path, const std::wstring& raw, uint32_t now) {
    if (m.name == "ui_s_LegalDocumentViewer" && path == kDocument && document_.set(raw)) document_due_ = now;
}

void Reader::document_label(const Movie& m, const std::string& clip, const std::string& label, bool changed, uint32_t now) {
    if (m.name != "ui_s_LegalDocumentViewer" || !changed) return;
    if (clip == "LegalDocViewer" && is_shown_label(label)) { document_.restart(); document_due_ = now; }
    if (clip == kWindow) document_due_ = now;
}

void Reader::tick_document(const Movie& m, uint32_t now) {
    if (!document_due_ || now - document_due_ < kOpenMs) return;
    const auto open = m.labels.find("LegalDocViewer");
    if (open == m.labels.end() || !is_shown_label(open->second)) return;  // loaded before it is opened
    document_due_ = 0;
    const auto kind = m.labels.find(kWindow);
    if (kind != m.labels.end() && kind->second == "image") return say(L"This document is shown as a picture, so it cannot be read here.", false);
    if (!document_.empty()) say(document_.part(), false);
}

bool Reader::document_scrolled(const Movie& m, const std::string& method, uint32_t now) {
    const bool down = method == "scrollWindowTextDown";
    if (m.name != "ui_s_LegalDocumentViewer" || (!down && method != "scrollWindowTextUp")) return false;
    const std::wstring part = document_.scrolled(down, now);
    if (part.empty()) return true;
    document_due_ = 0;
    say(part, true);
    return true;
}

// Reads on to the end by itself; any other speech stops it.
bool Reader::read_document() {
    for (const auto& [id, m] : movies_) {
        const auto open = m.labels.find("LegalDocViewer");
        if (m.name != "ui_s_LegalDocumentViewer" || open == m.labels.end() || !is_shown_label(open->second) || document_.empty()) continue;
        bool first = true;
        for (const std::wstring& part : document_.rest()) { sink_(part, first); first = false; }
        return true;
    }
    return false;
}

}  // namespace mka
