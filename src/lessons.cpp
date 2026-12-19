// SPDX-License-Identifier: GPL-3.0-only
// Tutorials and the fighters' combo lessons: what counts there is the instruction that stands now,
// the buttons in order, and which of them was the one that failed.
#include "reader.h"

#include "paths.h"
#include "screens.h"

namespace mka {
namespace {

constexpr uint32_t kHintMs = 600, kStepsSettleMs = 300;  // the rows are filled one after the other
const std::string kRows = "Screen.Grid.gridPos", kRow = kRows + ".Meter_", kTracker = "QuestTrackerVis.QuestTracker.";

// "[Down],[Towards]": a comma without a space is no pause.
std::wstring spaced(const std::wstring& text) {
    std::wstring out;
    for (size_t i = 0; i < text.size(); ++i) {
        out += text[i];
        if (text[i] == L',' && i + 1 < text.size() && text[i + 1] != L' ' && text[i + 1] != L']') out += L' ';
    }
    return out;
}

bool is_failure(const std::string& label) { return label == "failure"; }

}  // namespace

// Runs before labels and texts are stored, so `before` is what stood there.
void Reader::lesson_label(Movie& m, const std::string& clip, const std::string& label, bool changed, uint32_t now) {
    if (m.name == "ui_i_TutorialWindows") {
        if ((clip == kRows && changed) || (clip == "Screen" && is_shown_label(label))) { lesson_.steps_due = now; if (clip == "Screen") lesson_.steps_said.clear(); }
        return;
    }
    if (m.name == "ui_s_StoryQTE" && ends_with(clip, ".stick.fill") && changed) {  // the stick is pushed towards one of the two fighters
        const char* side = label == "leftgrow" ? "left" : label == "rightgrow" ? "right" : nullptr;
        if (!side) return;
        const std::wstring name = field(m, side[0] == 'l' ? "leftPlayerNameTransitions.leftPlayerName.Text" : "rightPlayerNameTransitions.rightPlayerName.Text");
        if (!name.empty()) say(name, true);
        return;
    }
    // The name that was chosen blinks, the other one fades. Without any input the game takes the left one.
    if (m.name == "ui_s_StoryQTE" && changed && label == "blinkout" && ends_with(clip, "PlayerNameTransitions")) {
        const std::wstring name = field(m, leaf(clip) == "leftPlayerNameTransitions" ? "leftPlayerNameTransitions.leftPlayerName.Text" : "rightPlayerNameTransitions.rightPlayerName.Text");
        if (!name.empty()) say(name + L", chosen", true);
        return;
    }
    if (m.name != "ui_i_Tutorial" || !changed) return;
    if (clip == "NumTimesVis.NumTimes" && label == "complete") return say(L"Complete", false);
    if (!starts_with(clip, kTracker + "quest") || leaf(clip) != "summary" || label != "complete") return;
    const std::wstring task = panel_text(m, clip + ".color.Text");
    if (task.empty()) return;
    int done = 0, all = 0;
    for (int i = 0; i < 8; ++i) {
        const std::string summary = kTracker + "quest" + std::to_string(i) + ".summary";
        if (panel_text(m, summary + ".color.Text").empty()) continue;
        const auto state = m.labels.find(summary);
        ++all;
        done += state != m.labels.end() && state->second == "complete";
    }
    say(task + L", complete, " + std::to_wstring(done) + L" of " + std::to_wstring(all), false);
}

void Reader::lesson_text(Movie& m, const std::string& path, const std::wstring& value, uint32_t now) {
    if (m.name == "ui_i_Tutorial" && path == "PromptVis.descriptionVis.description.descriptionText" && has_word(value) && !lesson_.hinted) lesson_.hint_due = now;
    if (m.name != "ui_i_TutorialWindows" || !starts_with(path, kRow) || path.size() <= kRow.size()) return;
    const int row = path[kRow.size()] - '0';
    if (row < 0 || row >= kLessonSteps) return;
    if (ends_with(path, ".Button.Text")) lesson_.steps_due = now;
    if (ends_with(path, ".TextStateVis.hitText.Text") && has_word(value)) { lesson_.result = row; lesson_.result_text = value; }
}

std::vector<std::wstring> Reader::lesson_steps(const Movie& m) const {
    static const char* const kCounts[] = {"zero", "one", "two", "three", "four", "five"};
    size_t count = kLessonSteps;
    if (const auto rows = m.labels.find(kRows); rows != m.labels.end())
        for (size_t i = 0; i < std::size(kCounts); ++i) if (rows->second == kCounts[i]) count = i;
    std::vector<std::wstring> out;
    for (size_t i = 0; i < count; ++i) {
        const auto text = m.texts.find(kRow + std::to_string(i) + ".Button.Text");
        if (text == m.texts.end() || !has_word(text->second.value)) break;
        out.push_back(spaced(text->second.value));
    }
    return out;
}

void Reader::tick_lesson(Movie& m, uint32_t now) {
    const auto numbered = [](const std::vector<std::wstring>& steps) {
        std::wstring line = std::to_wstring(steps.size()) + (steps.size() == 1 ? L" step" : L" steps");
        for (size_t i = 0; i < steps.size(); ++i) line += (i ? L". " : L": ") + std::to_wstring(i + 1) + L", " + steps[i];
        return line;
    };
    if (lesson_.hint_due && now - lesson_.hint_due >= kHintMs) {  // behind the first text and its button
        lesson_.hint_due = 0;
        lesson_.hinted = true;
        if (button_hints_) say(L"Right stick up and down go through the text, right stick click reads all of it", false);
    }
    if (lesson_.steps_due && now - lesson_.steps_due >= kStepsSettleMs) {
        lesson_.steps_due = 0;
        const auto screen = m.labels.find("Screen");
        const std::vector<std::wstring> steps = lesson_steps(m);
        if (screen != m.labels.end() && is_shown_label(screen->second) && !steps.empty())
            if (const std::wstring line = numbered(steps); line != lesson_.steps_said) { lesson_.steps_said = line; say(line, false); }
    }
    if (lesson_.result < 0) return;
    // Several inputs a second: the newest result replaces the one before it.
    const std::string row = kRow + std::to_string(lesson_.result);
    std::wstring line = std::to_wstring(lesson_.result + 1) + L" " + lesson_.result_text;
    const auto state = m.labels.find(row + ".TextStateVis");
    const auto button = m.texts.find(row + ".Button.Text");
    if (state != m.labels.end() && is_failure(state->second) && button != m.texts.end() && has_word(button->second.value)) line += L": " + spaced(button->second.value);
    lesson_.result = -1;
    say(line, true);
}

// Every exercise starts the fight anew: life bars and meters are set again each time, which is no news.
bool Reader::in_lesson() const {
    return std::any_of(movies_.begin(), movies_.end(), [](const auto& entry) { return entry.second.name == "ui_i_Tutorial"; });
}

// What stands on the screen now, in pieces to go through: text, task, count, tip, list of tasks, steps of the combo, buttons.
std::vector<std::wstring> Reader::lesson_parts() const {
    std::vector<std::wstring> parts;
    const auto shown = [this](const Movie& m, const std::string& path) {
        const auto text = m.texts.find(path);
        return text != m.texts.end() && has_word(text->second.value) && is_shown(m, path) ? text->second.value : std::wstring();
    };
    const auto add = [&](const std::wstring& part) { if (!part.empty()) parts.push_back(part); };
    for (const auto& [id, m] : movies_) {
        if (m.name != "ui_i_Tutorial") continue;
        add(joined({shown(m, "PromptVis.title.text"), shown(m, "PromptVis.descriptionVis.description.descriptionText")}));
        add(shown(m, "NumTimesVis.NumTimes.TextVis.Text"));
        add(shown(m, "TipVis.Tip.tipText"));
        std::vector<std::wstring> tasks;
        for (int i = 0; i < 8; ++i) {
            const std::string summary = kTracker + "quest" + std::to_string(i) + ".summary";
            const std::wstring task = shown(m, summary + ".color.Text");
            const auto state = m.labels.find(summary);
            if (!task.empty()) tasks.push_back(task + (state == m.labels.end() ? L"" : state->second == "complete" ? L", complete" : L", not complete"));
        }
        if (!tasks.empty()) add(shown(m, kTracker + "QuestTitle.QuestVis.Text"));
        parts.insert(parts.end(), tasks.begin(), tasks.end());
    }
    for (const auto& [id, m] : movies_) {
        if (m.name != "ui_i_TutorialWindows" || !is_shown(m, kRow + "0.Button.Text")) continue;
        const auto steps = lesson_steps(m);
        for (size_t i = 0; i < steps.size(); ++i) add(L"Step " + std::to_wstring(i + 1) + L", " + steps[i]);
    }
    return parts;
}

// All of it, for repeating it after a failed try.
std::wstring Reader::lesson_now() const {
    std::wstring out;
    for (const std::wstring& part : lesson_parts()) out += (out.empty() ? L"" : std::wstring(L".:!?").find(out.back()) != std::wstring::npos ? L" " : L". ") + part;
    return out;
}

// "[Select] View Demo": the button is the game's while that line is there.
bool Reader::lesson_uses_select() const {
    return std::any_of(movies_.begin(), movies_.end(), [this](const auto& entry) {
        const Movie& m = entry.second;
        if (m.name != "ui_i_Tutorial") return false;
        return std::any_of(m.texts.begin(), m.texts.end(), [&](const auto& text) { return text.second.value.find(L"[Select]") != std::wstring::npos && is_shown(m, text.first); });
    });
}

bool Reader::lesson_command(LessonMove move) {
    if (!in_lesson()) return false;
    const std::vector<std::wstring> parts = lesson_parts();
    if (parts.empty()) {  // between two exercises, or a scene that only shares the movie
        if (std::none_of(movies_.begin(), movies_.end(), [](const auto& entry) { return entry.second.name == "ui_i_TutorialWindows"; })) return false;
        sink_(L"Nothing to read", true);
        return true;
    }
    if (move == LessonMove::All) { lesson_.place = -1; sink_(spoken_tokens(lesson_now()), true); return true; }
    // Counts and check marks change all the time; another text or another number of pieces is something new.
    if (parts.size() != lesson_.places || parts.front() != lesson_.first) lesson_.place = -1;
    lesson_.places = parts.size();
    lesson_.first = parts.front();
    const int last = static_cast<int>(parts.size()) - 1;
    lesson_.place = std::clamp(lesson_.place + (move == LessonMove::Next ? 1 : -1), 0, last);
    sink_(spoken_tokens(parts[lesson_.place]) + L", " + std::to_wstring(lesson_.place + 1) + L" of " + std::to_wstring(last + 1), true);
    return true;
}

}  // namespace mka
