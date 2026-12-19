// SPDX-License-Identifier: GPL-3.0-only
// Puts the cursor on every list element of every movie, with a text in each field, and lists
// those where nothing is spoken. Usage: focus_sweep SCREEN_MAP (the output of tools/screen_map.py)
#include <cstdio>
#include <fstream>
#include <map>

#include "reader.h"

// "Cell_#.row#" with 2 becomes "Cell_1.row2": only the last number changes.
static std::string numbered(const std::string& pattern, int number) {
    std::string out;
    const size_t last = pattern.rfind('#');
    for (size_t i = 0; i < pattern.size(); ++i) out += pattern[i] != '#' ? std::string(1, pattern[i]) : i == last ? std::to_string(number) : "1";
    return "_root." + out;
}

int main(int count, char** arguments) {
    if (count < 2) return 2;
    struct Entry { char kind; std::string path; };  // F focus, B opens, T text, L other labels
    std::map<std::string, std::vector<Entry>> movies;
    std::ifstream map(arguments[1]);
    for (std::string line, movie; std::getline(map, line);) {
        if (line.compare(0, 3, "## ") == 0) movie = line.substr(3, line.find(' ', 3) - 3);
        else if (line.size() > 4) movies[movie].push_back({line[2], line.substr(4, line.find(' ', 4) - 4)});
    }
    int spoken = 0, silent = 0;
    for (const auto& [movie, entries] : movies) {
        for (const Entry& element : entries) {
            if (element.kind != 'F' || element.path.find('#') == std::string::npos || element.path.find("hadow") != std::string::npos) continue;
            int lines = 0;
            uint32_t now = 1000;
            mka::Reader reader([&](const std::wstring&, bool) { ++lines; });
            const auto wait = [&](uint32_t until) { for (until += now; now < until; now += 15) reader.tick(now); };
            reader.movie_opened(1, movie);
            reader.label_played(1, movie, "_root", "BuildOn", now);
            int text = 0;
            for (const Entry& other : entries)
                for (int i = 0; i < 3; ++i) {
                    if (other.kind == 'B') reader.label_played(1, movie, numbered(other.path, i), "BuildOn", now);
                    if (other.kind == 'T') reader.text_set(1, movie, numbered(other.path, i), L"text" + std::to_wstring(++text), now);
                }
            wait(4500);
            lines = 0;
            reader.label_played(1, movie, numbered(element.path, 1), "GainFocus", now);
            wait(900);
            if (lines) { ++spoken; continue; }
            ++silent;
            std::printf("silent  %s %s\n", movie.c_str(), element.path.c_str());
        }
    }
    std::printf("%d speak, %d silent\n", spoken, silent);
}
