// SPDX-License-Identifier: GPL-3.0-only
// Plays a log of the mod through the reader again and prints what would be said now.
// Usage: replay_log mk11-access.log
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <map>
#include <string>

#include "reader.h"

static std::wstring wide(const std::string& text) {
    std::wstring out;
    for (size_t i = 0; i < text.size();) {
        const unsigned char c = text[i];
        const int size = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
        wchar_t value = size == 1 ? c : c & (0xFF >> (size + 1));
        for (int k = 1; k < size && i + k < text.size(); ++k) value = (value << 6) | (text[i + k] & 0x3F);
        out += value;
        i += size;
    }
    return out;
}

int main(int, char** argv) {
    uint32_t now = 0;
    std::setlocale(LC_ALL, "C.UTF-8");
    mka::Reader reader([&](const std::wstring& text, bool interrupt) { std::printf("%10u %s%ls\n", now, interrupt ? "! " : "  ", text.c_str()); });
    reader.set_stop([&] { std::printf("%10u (speech stopped)\n", now); });
    bool running = false;
    float x1 = 0, x2 = 0;
    std::map<std::string, uintptr_t> ids;
    uintptr_t next = 1;
    std::ifstream in(argv[1]);
    for (std::string line, more; std::getline(in, line);) {
        // A text can go over several lines.
        while (line.find(" text  ") == 10 && line.find(" = \"") != std::string::npos && line.back() != '"' && std::getline(in, more)) line += "\n" + more;
        char* end = nullptr;
        const uint32_t time = std::strtoul(line.c_str(), &end, 10);
        if (!end || *end != ' ' || !time) continue;
        if (!now) now = time;
        for (; now + 15 <= time; now += 15) { reader.set_round(running, x1, x2, now); reader.tick(now); }
        const std::string rest = end + 1, kind = rest.substr(0, 4);
        if (rest.compare(0, 7, "speech:") == 0) { std::printf("%10u      (then: %s)\n", time, rest.c_str() + 8); continue; }
        if (const size_t at = rest.find("fight fighters "); at == 0) {  // "fight fighters 1 round 2 flags 4000a04 live 1 x 1075 1325 ..."
            int fighters = 0, round = 0, live = 0;
            unsigned flags = 0;
            if (std::sscanf(rest.c_str(), "fight fighters %d round %d flags %x live %d x %f %f", &fighters, &round, &flags, &live, &x1, &x2) == 6) running = fighters && round != -1 && flags & 4;
            continue;
        }
        if (rest.compare(0, 8, "button [") == 0) {
            const size_t raw = rest.find("] is [");
            if (raw != std::string::npos) reader.token_learned(wide(rest.substr(8, raw - 8)), wide(rest.substr(raw + 6, rest.size() - raw - 7)));
            continue;
        }
        if (rest.compare(0, 6, "sides:") == 0) {  // "sides: slots 8 9, here 0 1, online 1, own side 2"
            const size_t own = rest.find("own side "), online = rest.find("online ");
            if (own == std::string::npos || online == std::string::npos) continue;
            auto options = reader.options();
            options.player = rest[own + 9] == '2' ? 2 : 1;
            reader.set_options(options);
            reader.set_sides(true, rest[online + 7] == '1');
            continue;
        }
        if (rest.size() < 7 || rest[5] != ' ') continue;
        const size_t bar = rest.find(" | ");
        const std::string name = rest.substr(6, bar == std::string::npos ? bar : bar - 6);
        if (kind == "open") { reader.movie_opened(ids[name] = next++, name); continue; }
        if (kind == "clos") { reader.movie_closed(ids[name]); continue; }
        if (bar == std::string::npos) continue;
        const std::string body = rest.substr(bar + 3);
        if (!ids[name]) ids[name] = next++;
        if (kind == "text") {
            const size_t eq = body.find(" = \"");
            reader.text_set(ids[name], name, body.substr(0, eq), wide(body.substr(eq + 4, body.size() - eq - 5)), now);
        } else if (kind == "call") {
            const size_t open = body.find(" (");
            reader.function_called(ids[name], name, body.substr(0, open), body.substr(open + 2, body.size() - open - 3), now);
        } else if (kind == "pict") {
            const size_t eq = body.find(" = ");
            reader.image_set(ids[name], name, body.substr(0, eq), body.substr(eq + 3));
        } else if (kind == "show") {
            reader.visible_set(ids[name], name, body.substr(0, body.size() - 2), body.back() == '1');
        }
    }
    for (int i = 0; i < 300; ++i) reader.tick(now += 15);
}
