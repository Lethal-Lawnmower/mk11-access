#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Builds and runs the tests that need neither Windows nor the game.
set -eu
cd "$(dirname "$0")/.."; out=$(mktemp -d); trap 'rm -rf "$out"' EXIT
READER="src/reader.cpp src/lessons.cpp src/currency.cpp src/document.cpp src/move_list.cpp src/practice.cpp src/screens.cpp src/button_line.cpp src/controls.cpp src/gear.cpp src/kard.cpp src/text.cpp src/paged_document.cpp"
${CXX:-g++} -std=c++20 -Wall -Wextra -Isrc tests/reader_test.cpp $READER -o "$out/reader_test"; "$out/reader_test"
${CXX:-g++} -std=c++20 -Wall -Wextra -Isrc tests/arena_prompt_test.cpp -o "$out/arena"; "$out/arena"
${CXX:-g++} -std=c++20 -Wall -Wextra -Isrc tests/settings_menu_test.cpp src/settings_menu.cpp -o "$out/menu"; "$out/menu"
${CXX:-g++} -std=c++20 -Wall -Wextra -Isrc tests/fight_cues_test.cpp src/fight_cues.cpp src/tones.cpp src/settings.cpp -o "$out/cues"; "$out/cues"
KRYPT="src/krypt/havok_tag.cpp src/krypt/kinds.cpp src/krypt/krypt_map.cpp src/krypt/navigator.cpp src/krypt/noises.cpp src/krypt/package.cpp src/krypt/scene.cpp src/krypt/walk_map.cpp"
${CXX:-g++} -std=c++20 -O1 -Wall -Wextra -pthread -Isrc tests/krypt_test.cpp $KRYPT -o "$out/krypt"; "$out/krypt"
