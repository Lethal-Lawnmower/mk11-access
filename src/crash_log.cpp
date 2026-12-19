// SPDX-License-Identifier: GPL-3.0-only
#include "crash_log.h"

#include <windows.h>

#include <atomic>
#include <cstdarg>
#include <cstdint>
#include <cstdio>

#include "memory.h"

namespace mka::crash_log {
namespace {

constexpr int kMostFaults = 12;     // some programs cause faults on purpose and handle them
constexpr int kMostCallers = 40;
constexpr uintptr_t kStackBytes = 0x8000;

wchar_t g_path[MAX_PATH];
std::atomic_flag g_busy = ATOMIC_FLAG_INIT;
uintptr_t g_seen[kMostFaults];  // guarded by g_busy, like everything static below
int g_count = 0;

bool is_fault(DWORD code) {
    switch (code) {
        case EXCEPTION_ACCESS_VIOLATION: case EXCEPTION_IN_PAGE_ERROR: case EXCEPTION_ILLEGAL_INSTRUCTION: case EXCEPTION_PRIV_INSTRUCTION:
        case EXCEPTION_INT_DIVIDE_BY_ZERO: case EXCEPTION_STACK_OVERFLOW: case EXCEPTION_NONCONTINUABLE_EXCEPTION:
        case 0xC0000374:  // damaged heap
            return true;
    }
    return false;
}

// Straight to the file: the mod's log may be locked by the thread that broke.
void line(HANDLE file, const char* format, ...) {
    static char text[400];
    va_list args;
    va_start(args, format);
    const int size = std::vsnprintf(text, sizeof text, format, args);
    va_end(args);
    DWORD done = 0;
    if (size > 0) WriteFile(file, text, static_cast<DWORD>(size < (int)sizeof text ? size : (int)sizeof text - 1), &done, nullptr);
}

// "dinput8.dll+1234"; only the name of the file, not its folder. False outside of program code.
bool place_of(uintptr_t address, char (&out)[120]) {
    MEMORY_BASIC_INFORMATION info;
    if (!VirtualQuery(reinterpret_cast<void*>(address), &info, sizeof info) || info.State != MEM_COMMIT || info.Type != MEM_IMAGE) return false;
    if (!(info.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY))) return false;
    static char path[MAX_PATH];
    const DWORD size = GetModuleFileNameA(static_cast<HMODULE>(info.AllocationBase), path, MAX_PATH);
    const char* name = path;
    for (DWORD i = 0; i < size && i < MAX_PATH; ++i)
        if (path[i] == '\\' || path[i] == '/') name = path + i + 1;
    std::snprintf(out, sizeof out, "%.80s+%llx", size ? name : "?", static_cast<unsigned long long>(address - reinterpret_cast<uintptr_t>(info.AllocationBase)));
    return true;
}

// Whether the instruction before this address is a call.
bool follows_call(uintptr_t address) {
    uint8_t before[7];
    if (!read_bytes(address - sizeof before, before, sizeof before)) return false;
    const auto indirect = [&](int length) { return before[7 - length] == 0xFF && (before[8 - length] & 0x38) == 0x10; };
    return before[2] == 0xE8 || indirect(2) || indirect(3) || indirect(4) || indirect(6) || indirect(7);
}

void record(const EXCEPTION_RECORD& fault, const CONTEXT& at) {
    const uintptr_t address = reinterpret_cast<uintptr_t>(fault.ExceptionAddress);
    for (int i = 0; i < g_count; ++i)
        if (g_seen[i] == address) return;
    if (g_count == kMostFaults) return;
    g_seen[g_count++] = address;

    const HANDLE file = CreateFileW(g_path, FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;
    // The surest facts first, in case the rest cannot be read.
    line(file, "\r\nfault %08lx at %llx, thread %lu, time %lu\r\n", fault.ExceptionCode, (unsigned long long)address, GetCurrentThreadId(), GetTickCount());
    static char place[120];
    if (place_of(address, place)) line(file, "in %s\r\n", place);
    if (fault.NumberParameters >= 2 && (fault.ExceptionCode == EXCEPTION_ACCESS_VIOLATION || fault.ExceptionCode == EXCEPTION_IN_PAGE_ERROR))
        line(file, "%s address %llx\r\n", fault.ExceptionInformation[0] == 0 ? "reading" : fault.ExceptionInformation[0] == 1 ? "writing" : "running",
             (unsigned long long)fault.ExceptionInformation[1]);
    line(file, "rax %llx rbx %llx rcx %llx rdx %llx rsi %llx rdi %llx rbp %llx rsp %llx\r\n", at.Rax, at.Rbx, at.Rcx, at.Rdx, at.Rsi, at.Rdi, at.Rbp, at.Rsp);
    line(file, "r8 %llx r9 %llx r10 %llx r11 %llx r12 %llx r13 %llx r14 %llx r15 %llx\r\n", at.R8, at.R9, at.R10, at.R11, at.R12, at.R13, at.R14, at.R15);
    // Return addresses on the stack, nearest first. A few can be left over from earlier calls.
    int callers = 0;
    for (uintptr_t slot = at.Rsp & ~uintptr_t{7}; slot < at.Rsp + kStackBytes && callers < kMostCallers; slot += 8) {
        uintptr_t value = 0;
        if (!read_bytes(slot, &value, sizeof value)) break;
        if (value < 0x10000 || !place_of(value, place) || !follows_call(value)) continue;
        line(file, "  from %s\r\n", place);
        ++callers;
    }
    CloseHandle(file);
}

LONG CALLBACK on_exception(EXCEPTION_POINTERS* info) {
    // A second fault while writing down the first is left alone.
    if (is_fault(info->ExceptionRecord->ExceptionCode) && !g_busy.test_and_set()) {
        const DWORD error = GetLastError();
        record(*info->ExceptionRecord, *info->ContextRecord);
        SetLastError(error);
        g_busy.clear();
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

}  // namespace

void start(const std::wstring& file) {
    if (file.size() >= MAX_PATH) return;
    file.copy(g_path, file.size());
    AddVectoredExceptionHandler(1, on_exception);
}

}  // namespace mka::crash_log
