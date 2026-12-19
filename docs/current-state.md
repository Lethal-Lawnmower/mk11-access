# MK11 Access: current state

2026-12-19. **Beta 1, version 0.1.0**, on GitHub and in the beta channel of the Accessibility Mod Manager. The mod runs in the game with DirectX 11 and DirectX 12 under Proton on Linux and speaks through Orca. On Windows it loads and speaks through NVDA without the game (`.github/workflows/windows.yml`); nobody has run it in the game there yet.

## What it has

- Menus with description and position, message boxes, settings, controller page, fighter select with variations and locked fighters, loadouts, arenas, towers, rewards, leaderboards,
  Kombat Kard with histories and replays, Kustomize, Kollection, shops, story choices, results as a table, licence agreement.
- Move list with properties, tutorials, combo lessons, practice with frame data, the variations in the pause menu.
- Fights: round calls, combos with damage, Krushing Blows, Fatal Blow, Finish Him or Her, meters, a status button, optional sounds. Each has a setting.
- Currencies on one button, taken from the game's own texts.
- Its own settings menu, with the controller or the keyboard.
- Krypt: list of objects, a guided way with 3D sound, sounds of the things around the player. See [krypt-navigation.md](krypt-navigation.md).

It is modelled on Injustice 2 Access. Left out because MK11 has no such thing: clashes, gear figures, Mother Boxes, guilds, Multiverse.

## How far it is tested

| Part | Level |
|---|---|
| Main menu, graphics settings, the benchmark fight | in the game, DirectX 11 and 12 |
| Options, Kustomize, towers with fights and results, shop, move list, pause menu, practice, settings menu, fight sounds | in the game, DirectX 12 |
| Krypt: list, ways to chests, weak wall, both gongs and the doors they open | in the game, DirectX 12. DirectX 11: chests and a weak wall |
| Krypt: lifts, Goro's Lair, danger sounds | tests and simulation only |
| Events, seasons, AI battles, histories, replays, locked fighters | tests with made-up screens only |
| Windows, Xbox controller, keyboard in the game | not tested |
| How the game's servers treat a modified game | not known |

Without the game: `tests/run_tests.sh` passes; all 25 hook places are found in both programs; speech arrives through Prism at a stand-in for Orca;
the Krypt map, 3D sound and live reading pass against the installed files and a stand-in for the game's memory.

## Known gaps

- Rewards of a story chapter, the rarity of store items and some icons are pictures without a name. The mod does not invent one.
- Subtitles are not read: the dialogue is voiced.
- Whose combo it is comes from the last contact; otherwise "Combo, N hits" without a side.
- "Locked" in fighter select does not say why.
- The mod cannot read Steam's own on-screen keyboard. It has its own box for names instead.
- "Updating Game Data..." sometimes closes before it is said.
- Moving dangers in the Krypt: the sound says where they are, not when it is safe.

## Next

1. Lifts and Goro's Lair in the Krypt.
2. A first run on Windows.
3. What beta testers report. On Linux the manager can start only one of the two programs. The package names DirectX 12; whoever chooses DirectX 11 there gets no game. Installed by hand, both work.
