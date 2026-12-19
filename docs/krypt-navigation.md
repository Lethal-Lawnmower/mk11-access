# Krypt navigation and 3D sound

Built 2026-12-19. First run in the game the same day, see "First run".

## For the player

| Button | Does |
|---|---|
| Hold L1 | opens the list at the nearest item, or at the goal while navigating |
| D-pad up, down | category |
| D-pad left, right | item in the category, nearest first |
| Left stick click, with L1 held or up to 5 seconds after | starts the way there; on the current goal: stops |
| Left stick click otherwise | currencies, as everywhere |

While L1 is held the game does not see L1, the D-pad and the left stick click. Walking goes on.
A line: "Chest, 23 metres, ahead left, 4 of 31". Metres are on foot. "Way closed: Door, opens with the first gong" names the first closed thing on the way and, if known, what opens it. "No way found" items come last.

Categories: chests; soul spires; levers, chains and key objects; doors and walls; bodies; pots and other breakables; forge, shrine and kiosk; lifts; places. Empty ones are skipped.
Objects of the other half (surface or Goro's Lair) are left out; places are always there, lifts with the end in this half.

Sounds, each with its own volume in the settings, all from the direction where the thing is:

- The way: a repeated sound about 2.5 metres ahead on the route. Always the same sound: only its place in 3D tells the direction. It comes faster all the way to the goal: every 0.9 seconds from 30 metres on, every 0.2 seconds at the goal.
- Around the player, within 12 metres, the six nearest: chests, spires, key objects, doors, breakable walls, services, dangers. Pots and bodies are off at first. Walls muffle them.

Speech on the way: start, arrival, "... in the way", "Lift here, push the lever in its middle to go down" (only where the lift's platform is), "Blocked, looking for another way".

## How it works

| File in `src/krypt/` | Does |
|---|---|
| `package`, `havok_tag`, `scene` | read the game's packages and put all collision shapes in place |
| `walk_map` | where the player can stand, barriers, ways |
| `krypt_map`, `map_file` | the whole map; made once from the installed game, kept as `MK11Access/krypt.map` (68 MB). Made again when a package changes |
| `kinds` | the mod's own words for objects and places |
| `navigator`, `noises`, `list_pad` | list, route, sounds, buttons. No Windows, no game |
| `spatial_sound` | Steam Audio |
| `krypt` | reads the running game and joins the parts |

- The map is made in the background at the first start of the game, and loaded on entering the Krypt.
- Reading happens after the game's own update of the Krypt player (hook site KryptPlayer), 48 objects for each picture.
- Doors: each of the 107 doors, gates and walls has a short line in the map that crosses it and nothing else. The mod asks the game's own ray function (site KryptRay, called, not hooked) whether it is still there, three doors for each picture, within 80 metres. Farther ones count as unseen. A change makes a new route.
- The route is worked out from the goal to everywhere, so leaving the way needs no new one.
- Steam Audio (phonon.dll) only runs in the Krypt. Ears: the character's head, turned as the camera, because the stick follows the camera. The game's own sound is not touched.

## Checked

- The C++ reader gives the same bodies, triangles and coordinates as the Python tools.
- Map made under Proton in 2.6 s, loaded in 0.02 s. The sound walls (1.6 million triangles) take about 3.5 s more, meanwhile nothing is muffled.
- 400 simulated walks on the real map from random places, all doors open: 396 arrived. Two had no way to the rockslide (its reach was raised since, walks not repeated). Two got stuck, one of them beside a lift, where the simulation is crude.
- `tests/krypt_test.cpp` (invented level), `tests/run_krypt_test.sh` (3D sound; live part against a stand-in for the game's memory).
- Both hook sites match in both programs.

## First run in the game (2026-12-19, DirectX 12, DirectInput pad)

A few minutes in the courtyard. From the log:

- List, categories, items, start and stop work. First goal, a chest 8 metres away: "Arrived, Chest, ahead left", then the game's own price prompt. After opening, the list had 244 chests instead of 245.
- 970 of 970 objects read; the walk and the prompts fit the map. Reading costs 0.13 to 0.16 ms a picture, at most 0.36.
- The rays see doors: 32 were found closed. No door was opened in this run, so "gone" is not proven.
- The game's camera and the character's turn are read (206, 90, 359 degrees while walking).
- State 2: all spear and hammer chests, the amulet wheels, the Raiden statue and the hanging light. So it fits "something else has to be done first". Not spoken yet.
- **Fault:** the second goal, a lever 12 metres away, was never reached. It is behind the gate of the vault; the mod took a place 3 metres away, on this side of the wall, for good enough. Now a place counts only if it is about as near as the nearest place of all. Replayed with the doors of the log: "Lever, 12 metres, ahead right, way closed: Gate". Installed, not yet tried.

## Second run (2026-12-19, DirectX 11)

- List, doors, objects and speed are the same as with DirectX 12: 971 objects, 0.13 ms a picture, at most 0.39.
- Of the objects for the blindfold 42 were hidden and 10 not. Which ones is logged from the next run on.
- **Fault:** the way to a lever 123 metres away went through the lift in the palace, but that lift was still at the bottom, under the hammer's pedestal. The goal could not be reached. A lift has its only lever on the platform,
  and no button calls it, so it can only be taken where the platform is. At first three of the four are at the bottom; only the one behind Goro's door is at the top.
  Now the mod reads where each lift's lever is and plans with that. The list says "the lift is down". A ride is noticed too. Replayed with the doors of this log: the ways below now lead through Goro's door, "way closed: Door". Not yet tried in the game.

- The 400 simulated walks again, now with lifts that stay where they were ridden to: 378 arrived, 20 had no way, 2 got stuck. The simulation drops the player at random places,
  so the player can be above while both usable lifts are below; the cases looked at were of that kind.

## Third run (2026-12-19, DirectX 11)

- Arrived at a chest 13 metres away.
- A goal behind a weak wall: "way closed: Weak wall", then "Weak wall in the way, ahead". After it was broken the ray saw it as gone, the way went on, and the goal 15 metres away was reached.
- The prompt at the water puzzle was "Locked, locked": the game's own word and the mod's. Now once.
- The four lifts are read: one up, three down, as in the files.
- The ten objects for the blindfold that are not hidden are two hidden walls and eight pieces of decoration. So the list names two "Hidden wall" without the blindfold.

## Fourth run (2026-12-19, DirectX 12, version 0.1.0)

- The goal was the palace lift, twice. The list said "the lift is down", the way led to the empty place, and "Arrived" was said there. That did not tell the player that the lift cannot be used from above.
  Now: "not here, it is down and cannot be called", last in the list, and choosing it explains this instead of starting.
- Goro's door could not be chosen ("no way found"), because its middle is nearly 3.7 metres up. Fixed; as an obstacle it now has its name too. In this save the first closed thing on the way there is another one, the doors at (15, -2913), so "way closed: Door" is right.
- Level: tests and a replay with the doors of this log. Not yet tried in the game.

## Any save (2026-12-19)

Checked whether anything assumes one player's progress. Chests, levers, doors and lifts were already read from the running game. Four things were not right, all fixed:

- **Doors not looked at yet counted as open.** They are only asked for within 80 metres and in the same half. Now a door is gone, there, or unseen. What is itself an object that can still be used counts as closed, however far away.
  Over the rest the list says "way may be closed: Gate", the way starts, and "Way closed: Gate" is said when it turns out so.
- **The balcony with 28 objects was missing.** The floor of the lift's shaft there is 64 cm below the balcony, and the lift was joined to that floor. Lift ends must now be level with the platform.
- **The way over the broken bridge was missing:** an invisible wall in front of it is in the files twice, and the copy counted as fixed. Copies of switchable pieces are dropped now.
  The bridge counts as closed while the game still offers to repair it, or while the ray meets the wall.
- **The way over the drawbridge was missing,** three chests and a soul spire, because the files have it raised. Its lowered place comes from the last key of its own animation; the raised bridge and an invisible wall close it.

The places of lifts, the names of places and the dangers are the same for everyone: they are part of the level.

Invented saves on the real map, from nothing opened to everything opened, with a walk in each: 128 of 148 arrived, 17 stopped at a door that was closed and was named. Two were limits of the simulation (no rides, a start inside a rockslide).
One showed a fault: the sound cut the corner of a closed half of a door. Fixed.
Level: tests and simulation. Not tried in the game: both bridges, the balcony, and whether the ray meets the invisible walls.

## Fifth run (2026-12-19, DirectX 12, version 0.1.0 as of the fourth run)

- From the courtyard the goal was a lift in Goro's Lair. The way led to the doors at (15, -2913), "Door in the way", and nothing said that only the second gong opens them, which lies behind them. The player was stuck there.
- The lower end of the palace lift was offered from above as "5 metres", in a straight line through the floor.
- Chests were offered by the game where the list had them; prices were read.

Changed:

- **What opens a closed door is said:** "way closed: Door, opens with the first gong". The table (`opener_of` in `kinds.cpp`) comes from the level's event graphs and names objects, not coordinates.
- **Doors are taken in the order they can be opened** (`Navigator::by_progress`): first everything open, then what lies behind doors whose gong, lever, chain or tool can be reached, and so on.
  So the way to the second gong no longer leads through the door that it opens. For this save: anything in the lair, "opens with the first gong"; first gong, "way closed: Weak wall". That is the order of the guides.
  A tool counts as missing while the object that gives it can still be used.
- **Metres are now on foot behind closed doors too.** Lifts are only listed at the end in the player's half.
- The two gongs have their own names.
- **Map fault:** seams between floor pieces, 15 to 45 cm wide, counted as gaps. One ran behind the doors that the first gong opens, so no way ever led through them, and one split the bank before the vault. Gaps narrower than the body (56 cm) are closed now.

Invented saves again, 60 walks: 49 arrived, 8 stopped at a closed door that was named, 3 brushed the edge of a closed half of a double door or an egg sac, which the simulation counts as stuck.
Level: tests and a replay with the doors of this log. Not yet tried in the game.

## Sixth run (2026-12-19, DirectX 12)

"The map of the Krypt could not be made." The saved map was only made again when the game's packages changed, not when the mod writes maps in a new way, so the new version kept the old file and could not read it.
Now the format is checked too, and a map that cannot be read is made again. `tests/run_krypt_test.sh` covers a map of another version and a damaged one; before, it only ever started without a map.

Seen twice in the crash log: closing the game while in the Krypt ends in a fault in ntdll (reading 3f0), called from the game, with no part of the mod in the trace, after the game had closed its screens. Whether it also happens without the mod is not known.

## Seventh run (2026-12-19, DirectX 12)

Worked in the game: the map was made again by itself (3.9 s); courtyard, weak wall, first gong ("Arrived", its doors opened), forge, mountain pass, shrine, second gong ("Arrived", its doors opened). "Way closed: Weak wall" was said before and "Weak wall in the way" at the wall.

The player noticed some lag. What was measured:

| What | Cost |
|---|---|
| Reading in the game's own update | 0.13 ms a picture, at most 2.9 ms |
| The mod's clock, under the lock that the game's controller reading waits for (replay on the PC) | 0.01 ms, at most 1.1 ms |
| Pictures in the log, one sample every 3 s | all 16 to 17 ms apart, so 60 a second; short stutters between the samples would not show |
| Searching the map for the list or a way, on a thread of its own | 220 to 290 ms: the wait after holding L1 and before the first beacon |

Changed: the search looks up neighbours beforehand (`WalkMap::prepare`), sorts by steps of one cell in place of a heap, and `nearest` looks from the inside out. The lengths are identical to the old search on the real map. List: 220 to 130 ms in the replay; ways about 250 to 150 ms.
The log now has, every half minute, the number of late pictures (over 40 ms) and the longest wait, and a line whenever the game waited more than 5 ms for the mod. A stutter can be assigned with that.

The fault when the game is closed in the Krypt came a third time, at the same place.

## Not known until another run in the game

The log has lines starting with "Krypt:" for each of these.

1. Objects in Goro's Lair and the pit.
2. Whether hidden blindfold objects count as hidden. The list should not give them away. None was named in the first run; the next log counts them ("for the blindfold").
3. Whether an opened door or gate is noticed; a broken wall is. Whether a lift's lever is read at its new place after a ride ("lift at ... is up").
4. Danger sounds and muffling, by ear.
5. The player's height and step, which the map assumes.
6. The meaning of chest kinds 04, 05, 06 (spear, hammer, blindfold), inferred from names.
7. Moving dangers: the sound marks where they hang, not when it is safe.
8. The Kollector is a place, not a live object: the mod does not know whether he is there.

## Failed on the way

- Adding the surface before the lair made every surface place count as lair. Fixed.
- Keeping places on rocks and roofs made the start of a route land on them. The map now holds only what is connected.
- Preparing the sound walls on the same thread as the list kept the list silent for seconds. Found by the test.
