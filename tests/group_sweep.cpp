// SPDX-License-Identifier: GPL-3.0-only
// Opens every clip with a text that the reader should speak by itself, using only labels that the movie really has,
// and lists the texts that stay silent with all of them, the first time or when the clip comes back with the same text.
// Usage: group_sweep SCREEN_MAP (the output of tools/screen_map.py)
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>

#include "paths.h"
#include "reader.h"
#include "screens.h"
#include "text.h"

static std::string numbered(std::string path) {
    for (char& c : path) if (c == '#') c = '1';
    return path;
}

// A fixed but mixed choice: the labels of two clips on the way can depend on each other.
static size_t pick(unsigned choice, const std::string& clip) { return std::hash<std::string>()(clip + std::to_string(choice)); }

int main(int count, char** arguments) {
    if (count < 2) return 2;
    struct Movie { std::map<std::string, std::vector<std::string>> labels; std::vector<std::string> texts; };
    std::map<std::string, Movie> movies;
    std::ifstream map(arguments[1]);
    for (std::string line, movie; std::getline(map, line);) {
        std::vector<std::string> labels;
        std::string label;
        if (line.compare(0, 3, "## ") == 0) {
            movie = line.substr(3, line.find(' ', 3) - 3);
            const size_t at = line.find("root labels:");
            if (at == std::string::npos) continue;
            for (std::istringstream in(line.substr(at + 12)); in >> label;) labels.push_back(label.substr(0, label.find('@')));
            movies[movie].labels[""] = labels;
            continue;
        }
        if (line.size() < 5) continue;
        const std::string path = line.substr(4, line.find(' ', 4) - 4);
        if (line[2] == 'T') { movies[movie].texts.push_back(path); continue; }
        if (const size_t at = line.find(" : "); at != std::string::npos)
            for (std::istringstream in(line.substr(at + 3)); std::getline(in, label, ',');) labels.push_back(label);
        movies[movie].labels[path] = labels;
    }
    int fine = 0, silent = 0, once = 0;
    for (const auto& [name, movie] : movies)
        for (const std::string& pattern : movie.texts) {
            const std::string path = numbered(pattern);
            bool wanted = false;
            for (const mka::TextGroup& group : mka::text_groups())
                if (mka::movie_matches(group.movie, name))
                    for (const char* field : group.fields) wanted = wanted || mka::find_fragment(path, field) != std::string::npos;
            if (!wanted) continue;
            std::vector<std::string> above;  // from the root down
            for (size_t dot = 0; dot != std::string::npos; dot = pattern.find('.', dot + 1)) above.push_back(pattern.substr(0, dot));
            int best = 0;
            for (unsigned choice = 0; choice < 80 && best < 2; ++choice)
                for (const bool side : {false, true}) {
                    int lines = 0;
                    uint32_t now = 5000;
                    mka::Reader reader([&](const std::wstring& line, bool) { lines += line.find(L"Word") != std::wstring::npos; });
                    reader.set_button_hints(true);
                    mka::Reader::Options options;
                    options.player = side;
                    reader.set_options(options);
                    const auto wait = [&](uint32_t until) { for (until += now; now < until; now += 15) reader.tick(now); };
                    const auto play = [&](bool open) {
                        for (const std::string& clip : above) {
                            const auto found = movie.labels.find(clip);
                            if (found == movie.labels.end() || found->second.empty()) continue;
                            std::vector<std::string> good, other;
                            const std::string* hidden = nullptr;
                            for (const std::string& label : found->second) {
                                const std::string l = mka::small(label);
                                if (mka::is_hidden_label(l)) hidden = &label; else if (mka::is_shown_label(l)) good.push_back(label); else other.push_back(label);
                            }
                            good.insert(good.end(), other.begin(), other.end());
                            const std::string target = clip.empty() ? "_root" : "_root." + numbered(clip);
                            if (!open) { if (hidden) reader.label_played(1, name, target, *hidden, now); }
                            else if (!good.empty()) reader.label_played(1, name, target, good[choice < 12 ? choice % good.size() : pick(choice, clip) % good.size()], now);
                        }
                    };
                    reader.movie_opened(1, name);
                    play(false);
                    reader.text_set(1, name, "_root." + path, choice % 2 ? L"Word one" : L"[A] Word [B] Wordy", now);
                    play(true);
                    wait(5000);
                    const bool first = lines > 0;
                    lines = 0;
                    play(false);
                    wait(1000);
                    play(true);
                    wait(5000);
                    best = std::max(best, first ? lines ? 2 : 1 : 0);
                }
            if (best == 2) ++fine;
            else { ++(best ? once : silent); std::printf("%s  %s %s\n", best ? "once  " : "silent", name.c_str(), pattern.c_str()); }
        }
    std::printf("%d speak each time, %d only the first time, %d silent\n", fine, once, silent);
}
