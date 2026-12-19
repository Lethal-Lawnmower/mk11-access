# First test in the game

Do it once with the DirectX 11 version and once with the DirectX 12 version.

Offline. The log is `MK11Access/mk11-access.log`. **F3** reads the whole screen, **Select** repeats.

| # | Do | Should say |
|---|---|---|
| 1 | Start the game | "MK11 Access loaded. Speech through ..." |
| 2 | Title, licence agreement if shown, main menu | item, description, "1 of N" |
| 3 | Settings: change one value | the row; then only the new value |
| 4 | F2 | the mod's own settings |
| 5 | F4 outside a fight | currencies shown on the screen |
| 6 | Local fight: fighter, loadout, arena | their names |
| 7 | One round; Select in the fight | FIGHT, combos, meters; health, meter, time, distance |
| 8 | Pause, move list: change page, scroll, tag a move | kind, heading, move, buttons, place in the whole list, then figures; "Tagged 1/10" |
| 9 | End of the fight | winner, results row by row |
| 10 | Tutorial, first lesson | instruction, tasks, "complete" |
| 11 | Practice with frame data | values after a move |
| 12 | Towers (portals, rewards button), Kustomize, store description, Krypt, story (title cards, skip a scene early) | whatever is there; note silence, doubled text and times counted aloud |

Most useful to hear about: silence, something said twice, texts from another screen.

## Greyed-out fighters and the Kombat Kard (added 2026-12-19)

1. Local fight: move over the whole fighter grid. A greyed-out fighter says "locked". Look for `pict` lines with `_lock` or `_cs` in the log.
2. Kustomize, characters: the same fighter also has the game's buy or download text.
3. Kombat Kard, Kareer Stats: go through all eight lines. Enter Online Character History, a fighter's breakdown, Match Replays with its options, and Medallions. Each entered page must speak at once.
4. Profile card: icons and backgrounds, with names and "locked".

## Controller, settings menu, sounds (added 2026-12-19)

1. Any menu: hold Create, press Options. "Accessibility settings. ..." Up and down, left and right, Circle closes. The game behind it must not move. In the log: `pad: DirectInput, first use of button ...`.
2. In the settings, "Listen to a sound": left and right play each one.
3. Practice: jump over the opponent (side switch), walk to the edge (thud). The log has `fight sounds on`.
4. Practice: Create says position, health, meters. With the fight running, Create with Options says "Pause the fight first".
5. Pause, move list, wait for the figures, go back: they stop, "MOVE LIST, 1 of 9" follows. Close the pause menu while the quick reference is read: silence.
6. F2 on the keyboard does the same as 1.
7. Pause, VARIATIONS: "You: ..., ABILITIES, ..." and "Opponent: ..." follow the line. Moving on cuts them off; coming back says them again.
8. Kustomize, Characters, a fighter, a variation, GEAR, Cross on a slot: the first piece is said with quality and sockets; a locked one says where it is found.
9. Story, a chapter: finished fights are "complete", not "LOCKED". Kollection, then back: "KUSTOMIZE, KOLLECTION, ...".
10. Win a match: "... WINS", then the rewards, then KONTINUE. Square (TOGGLE DETAILS) there: the table of what paid how much.
11. Kustomize, a fighter, KOSMETICS: skins by name, cinematics and finishers with their details, "... of ..." in long lists, and the slot again after Circle.
12. Currency: left stick click or F4 in the main menu, the shop and the Kard (not in a fight). "... Last seen: ..." must match the amounts after a purchase or a reward.
13. Kustomize, Characters: the fighter's collection follows the name and is cut off by moving on. Is it too long? AI BEHAVIOR: "... points used", and after a change the new number.
14. Premium shop: prices with "Time Krystals". Tutorial: reward in the same line.
15. Leaderboards and Race Against Time: "You: rank ...". AI battle: opponent list, result, battle log pages.

## Krypt navigation (added 2026-12-19)

With headphones. The first start after installing makes the map; wait at the main menu for a few seconds.

1. Enter the Krypt, hold L1: "Chests: ...". Go through categories and items with the D-pad. The game must not react.
2. Choose a near chest, click the left stick, let go of L1. Turn until the sound is in front, walk; it gets faster. "Arrived" at the chest.
3. Open it and hold L1 again: it must be gone from the list.
4. Choose something behind a closed door: "way closed: ...". Open or break the door: the way goes on.
5. Take a lift with a goal below.
6. Walk past chests, levers and a danger: each sound from its side, duller behind a wall.
7. Inventory, map, pause menu: no sounds, and L1 does what the game wants.
8. Accessibility settings: the eight Krypt volumes and "Listen to a sound".
