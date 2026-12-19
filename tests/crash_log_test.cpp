// SPDX-License-Identifier: GPL-3.0-only
// Breaks on purpose, in a program of its own, and checks what was written down.
#include <windows.h>

#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>

#include "crash_log.h"
#include "memory.h"

namespace mka {
bool read_bytes(uintptr_t address, void* out, size_t size) {
    SIZE_T done = 0;
    return address >= 0x10000 && ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(address), out, size, &done) && done == size;
}
}

__attribute__((noinline)) void broken(volatile int* where) { *where = 1; }
__attribute__((noinline)) void caller(volatile int* where) { broken(where); std::puts("not reached"); }

LONG WINAPI last(EXCEPTION_POINTERS*) {  // where the game would write its dump
    std::ifstream file("crash_log_test.txt", std::ios::binary);
    const std::string text((std::istreambuf_iterator<char>(file)), {});
    std::fputs(text.c_str(), stdout);
    int failed = 0;
    for (const char* part : {"fault c0000005", "in crash_log_test.exe+", "writing address 1238", "  from crash_log_test.exe+"})
        if (text.find(part) == std::string::npos) { std::printf("FAILED: no \"%s\"\n", part); ++failed; }
    std::puts(failed ? "failed" : "all passed");
    std::fflush(stdout);
    ExitProcess(failed);
}

int main() {
    DeleteFileA("crash_log_test.txt");
    mka::crash_log::start(L"crash_log_test.txt");
    SetUnhandledExceptionFilter(last);
    caller(reinterpret_cast<volatile int*>(0x1238));
    return 1;
}
