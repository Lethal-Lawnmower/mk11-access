// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <string>

// Writes down where the game or the mod broke. Injustice 2's own dump stayed empty under Proton; MK11's is not checked.
namespace mka::crash_log {

// Faults are added to this file. It is only created when there is one.
void start(const std::wstring& file);

}
