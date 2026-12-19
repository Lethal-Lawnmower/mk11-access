// SPDX-License-Identifier: GPL-3.0-only
// Practice mode: recording, playback and the frame data the player has switched on.
#include "reader.h"

#include "paths.h"
#include "screens.h"

namespace mka {
namespace {

constexpr uint32_t kRecorderMs = 150, kFramesMs = 300;  // the figures change while the move is running
const std::string kElements = "BaseScreen.Elements.";

}  // namespace

void Reader::practice_label(Movie& m, const std::string& clip, const std::string& label, uint32_t now) {
    if (m.name == "ui_i_PracticeOptions" && clip == "_root" && starts_with(label, "buildon")) {
        // Three pages in one movie. Only the movie's own label tells which one is open.
        const std::string open = label == "buildonai" ? "aiOptions" : label == "buildonpractice" ? "practiceOptions" : label == "buildonrecord" ? "recordOptions" : "";
        if (open.empty()) return;
        m.title.clear();
        for (const char* page : {"aiOptions", "practiceOptions", "recordOptions"}) {
            if (page == open) m.invisible.erase(page); else m.invisible.insert(page);
        }
    }
    if (m.name != "ui_i_Recorder") return;
    if (clip == "recorder.meterState") practice_.recorder_due = now;
    if (clip == "_root" && label == "buildon") practice_.recorder_due = now;
    if (clip == "_root" && label == "buildoff") {
        if (practice_.recording) say(L"Stopped", true);
        practice_.recording = false;
        practice_.recorder_due = 0;
    }
}

// Some options change another one: "BLOCK ESCAPE" on sets "BLOCK MODE" to "ALWAYS".
std::wstring Reader::other_settings(Movie& m, const std::string& changed) {
    if (m.name != "ui_i_PracticeOptions") return {};
    std::wstring line;
    for (const auto& [path, text] : m.texts) {
        if (!has_fragment(path, "option#.ToggleValue.Value.Text") || !is_shown(m, path)) continue;
        std::wstring& known = m.settings[path];
        const auto title = m.texts.find(parent(parent(parent(path))) + ".ToggleElement.Title");
        if (!known.empty() && known != text.value && path != changed && title != m.texts.end()) line += L", " + title->second.value + L" " + text.value;
        known = text.value;
    }
    return line;
}

void Reader::practice_text(const Movie& m, const std::string& path, uint32_t now) {
    if (m.name != "ui_i_PracticeHUD" || !has_fragment(path, "frameData.Cell_#.Text1.Text")) return;
    if (starts_with(path, kElements + (me() ? "frameDataRight." : "frameDataLeft."))) practice_.frames_due = now;
}

// The practice display shows the level of every attack that connects: HIGH, MID, LOW, OVERHEAD, THROW (ui_i_PracticeHUD, a ring of ten cells).
// Logged in a tutorial (2026-12-13, 53 writes): each one in the same tick as a contact, whose kind matches it. The contact says who was hit and if it was blocked.
void Reader::practice_hit(const Movie& m, const std::string& path, const std::wstring& value, uint32_t now) {
    if (m.name != "ui_i_PracticeHUD" || !has_fragment(path, "DamageBase.Damage.Cell#.HitText.text") || !has_word(value) || demo_) return;
    const auto display = m.labels.find(kElements + "DamageBase");
    if (display != m.labels.end() && is_hidden_label(display->second)) return;
    std::wstring line = value;
    if (last_contact_.time && now - last_contact_.time < 100) {
        if (last_contact_.victim == me()) line = L"Opponent's " + line;
        if (last_contact_.blocked) line += L", blocked";
    }
    say(line, false);
}

void Reader::tick_practice(const Movie& m, uint32_t now) {
    if (m.name == "ui_i_Recorder" && practice_.recorder_due && now - practice_.recorder_due >= kRecorderMs) {
        practice_.recorder_due = 0;
        const auto open = m.labels.find("_root"), state = m.labels.find("recorder.meterState");
        if (open == m.labels.end() || !is_shown_label(open->second) || state == m.labels.end()) return;
        const auto help = m.texts.find("recorder.navText.text");
        practice_.recording = true;
        say((state->second == "record" ? L"Recording" : L"Playing") + (help != m.texts.end() && has_word(help->second.value) ? L", " + help->second.value : std::wstring()), true);
    }
    if (m.name == "ui_i_PracticeHUD" && practice_.frames_due && now - practice_.frames_due >= kFramesMs) {
        practice_.frames_due = 0;
        if (const std::wstring line = frame_data(m); !line.empty()) say(line, false);
    }
}

// Start-up, active, recovery and the advantages, under the game's own headings.
std::wstring Reader::frame_data(const Movie& m) const {
    const std::string side = kElements + (me() ? "frameDataRight" : "frameDataLeft");
    std::wstring line;
    for (int i = 1; i <= 6; ++i) {
        const std::string cell = side + ".frameData.Cell_" + std::to_string(i);
        const auto head = m.texts.find(cell + ".Text0.Text"), value = m.texts.find(cell + ".Text1.Text");
        if (head == m.texts.end() || value == m.texts.end() || !has_word(head->second.value) || !has_word(value->second.value) || !is_shown(m, value->first)) continue;
        std::wstring figure = value->second.value;
        if (figure[0] == L'-') figure = L"minus " + figure.substr(1);  // speech often leaves the sign out
        line += (line.empty() ? L"" : L", ") + head->second.value + L" " + figure;
    }
    return line;
}

}  // namespace mka
