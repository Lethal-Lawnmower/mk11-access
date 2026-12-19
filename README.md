# MK11 Access

A screen-reader mod for **Mortal Kombat 11** on Steam, built on the work for Injustice Access.

**Beta 1 is out:** get it through the [Accessibility Mod Manager](https://github.com/RealAmethyst/AccessibilityModManager) (under Sources, add `lethal-lawnmower`) or from the [releases](https://github.com/Lethal-Lawnmower/mk11-access/releases).
It runs in the game with DirectX 11 and 12 on Linux (Proton). On Windows, loading and speech with NVDA are checked, but nobody has tried it in the game there yet. State: [docs/current-state.md](docs/current-state.md).

It reads menus, settings, message boxes, fighter select, fights, results, move lists, tutorials and practice through your screen reader,
with optional sounds for fights, and guides you through the Krypt with a list and 3D sound. How the game's servers treat a modified game is not known.

## Documents

- [Current state](docs/current-state.md): what is done, checked, open
- [Engine findings](docs/engine-findings.md): how the game works, addresses
- [Screens](docs/screens.md): how screens are read
- [Krypt navigation and 3D sound](docs/krypt-navigation.md), tried in the game ([sounds](docs/krypt-sounds.md) can be replaced). Research behind it: [map for a pathfinder](docs/krypt-map.md), [what opens what](docs/krypt-unlocks.md), [player and movement](docs/krypt-movement.md), [objects and map](docs/krypt-objects.md), [interface and scripts](docs/krypt-interface.md)
- [Test plan](docs/test-plan.md) and [player's guide](docs/start-here.txt)
- [Releases and the mod manager](docs/release.md)
- [Third-party parts](third_party/PROVENANCE.md)

## Build and test

Needs CMake and MinGW-w64 for x86_64. The speech files go into `third_party/prism/bin` and `wine`, see the provenance file. Steam Audio's `phonon.dll` goes into `third_party/steamaudio/bin`.

```sh
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE="$PWD/tools/mingw-x86_64.cmake" -DCMAKE_BUILD_TYPE=Release
cmake --build build
tests/run_tests.sh                                   # the reader, without Windows or the game
tests/run_speech_test.sh build PROTON_DIR            # speech, with a stand-in for Orca
tests/run_site_test.sh build GAME/Binaries/Retail PROTON_DIR   # hook places, without running the game
tests/run_krypt_test.sh build GAME/Binaries/Retail PROTON_DIR  # the Krypt's map, 3D sound and live reading, without the game
python3 tools/install_linux.py GAME/Binaries/Retail  # --uninstall removes it
```

`tools/` also holds the scripts for studying your own copy of the game. Nothing from the game is in this project; `private/` is ignored by git.
This project is not connected to the makers of the game.

## Licence

[GNU General Public License, version 3](LICENSE), with a [permission to combine the mod with the game and with Steam Audio](LICENSE-EXCEPTION.md).
The Krypt sounds by Amethyst are used with permission and are not under the GPL: [notice](third_party/krypt-sounds/NOTICE.txt).
Third-party parts keep their own licences: [third_party/PROVENANCE.md](third_party/PROVENANCE.md).
