// SPDX-License-Identifier: GPL-3.0-only
// g++ -std=c++20 -Isrc tests/arena_prompt_test.cpp
#include <cstdio>

#include "arena_prompt.h"

static int failed = 0;
static void check(bool ok, const char* what) { if (!ok) { ++failed; std::printf("FAILED %s\n", what); } }

int main() {
    mka::ArenaPrompt prompt;
    check(prompt.shown(true, 100), "first prompt, right after the start");
    check(!prompt.shown(true, 200), "still on");
    check(!prompt.shown(false, 300) && !prompt.shown(true, 550), "back at once is the same object");
    check(!prompt.shown(false, 600) && prompt.shown(true, 1000), "back later is announced again");
    std::puts(failed ? "FAILED" : "all passed");
    return failed != 0;
}
