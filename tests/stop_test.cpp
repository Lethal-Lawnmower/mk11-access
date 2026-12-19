// SPDX-License-Identifier: GPL-3.0-only
// Says a line and stops it again, through the mod's own speech thread. Run by run_load_test.sh.
#include <windows.h>

#include "log.h"
#include "speech.h"

int main() {
    mka::log_open(L"MK11Access\\stop-test.log");
    mka::speech::start(L"MK11Access");
    Sleep(2000);
    mka::speech::say("a long line", false);
    Sleep(300);
    mka::speech::stop();
    Sleep(500);
    return 0;
}
