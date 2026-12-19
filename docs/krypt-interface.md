# Krypt: interface, scripts and progress

Date: 2026-12-19. Static reading of both programs, the interface movies and the script files. Nothing here has been seen in a running game.

How to read this file:

- "Read in the code" means the instructions of the program say so.
- "Read in the files" means the movie or script file says so.
- "Inferred" means a conclusion from names or context.
- Addresses are offsets from the start of the program image, in hexadecimal. The first is MK11.exe, the second MK11_DX12.exe.
- "Manager" is the Krypt manager object. Player and movement: `krypt-movement.md`. Objects: `krypt-objects.md`.

## Short answer

1. The game writes the player's world position as a text into the HUD, all the time. The mod can take X and Y from there without a new hook.
2. The map is only a picture. It has no names, icons, waypoints or fast travel. It does show which world direction is up, so compass words are possible.
3. The prompt texts already say what the object in reach does and what it costs. The program also has a kind number for each object. Together they give "chest, 5,000 Koins".
4. When the player cannot pay, the game empties the action text. Only the price and the locked button text are left. The mod must add the kind of object there.
5. Hints such as "what to do with the hammer" use the blindfold prompt clip, or a confirmation box. The table in `src/screens.cpp` already covers both.
6. The death screen has no text. The mod must speak for it.

## The movies

All clips, texts and labels: read in the files. Which function writes them: read in the code.

### ui_kr_HUD, always open in the Krypt

| Clip under baseScreen | What a sighted player learns | In src/screens.cpp |
|---|---|---|
| TimeLocationMain | place name, clock, X and Y | place name only |
| BlindfoldPromptVis | how to take off the blindfold; also all timed hints | yes |
| RewardsSlideoutsVis, 6 slides | items received | yes |
| ConsumableTimersVis, 5 timers | time left of a konsumable | no |
| DeathScreenVis | that the player died; a picture only | no |
| DonationPopupVis | shrine offering | yes |
| ChestResetPopupVis | kiosk: refill chests for koins | yes |
| KollectorStoreVis | the Kollector's shop | yes, but not "cannot afford" |
| InventoryWalletModule, InventoryModule | items, konsumables, forge, portal key | yes, by the general lines for "*" |
| InventoryWalletModule, walletVis | koins, souls, hearts | yes, by the money key |

- The time, place and wallet clips are opened by one function at the end of the Krypt's start. The start script calls it. Read in the code and in the files.
- The place name is written in every frame. It changes when the level or a script sets a new area.
- The konsumable timers open themselves.

### ui_kr_World, the prompts in the world

- Five prompt clips, Prompt_0 to Prompt_4. Read in the files.
- Prompt_0 is the normal interact prompt. Prompt_1 is the spear prompt. Read in the code. No use of the other three was found.
- Layout "Regular": one action text. Layout "Special": a title and a description.
- Other parts: price, button text, a ring for holding the button, and the state Normal or Locked.

### ui_kr_Map, the map

- Labels: MapVis opens and closes; MapMain is Sector1 to Sector4; FogOfWarMain is on or off. There is also a cursor and a view cone.
- There is no text at all.

## The map

Read in the code:

- map across = world Y times 0.0268587, plus 506
- map down = 523 minus world X times 0.0268587
- The view cone turns clockwise with the camera's yaw. 180 degrees is 32768 of the yaw number. The code divides by 32767.

So:

- Growing X is up on the map. Growing Y is right on the map.
- Yaw 0 looks up on the map. A growing yaw turns right. This agrees with `krypt-movement.md`.
- Compass words: up can be called north and right east. This is our convention. The picture has no compass rose.
- World 0, 0 lies near the statue in the middle of the courtyard picture. Inferred from the picture.

Sectors, manager +1078. Read in the code:

| Number | Script name | Label on the map |
|---|---|---|
| 0 | MapCourtyard | Sector1 |
| 1 | MapHive | Sector2 |
| 2 | MapGorosLair | Sector3 |
| 3 | MapPit | Sector4 |

Fog of war:

- The script sets up 79 places. Each belongs to a sector. Walking there uncovers the map.
- Inferred: this list could tell "explored" from "not explored". Offsets: manager +C68, count +C70, entry size 28, sector at +10.

Area names:

- The level or a script gives a key, and sometimes a sector. The program looks the key up in text section "Krypt" and keeps the translated name at manager +BA8.
- The start value is the key AreaUnknown.
- The names themselves could not be read. The text files are encrypted and were left alone. The key list is at manager +BB0 while the game runs.
- The game has no function from position to place name. Level triggers set it.

Quick travel:

- The map has none.
- The code has a teleporter list with text keys. The Krypt script fills in two places only, LivingForestPortal and LivingForestMonsterTree. Read in the files.
- Whether the player can use them, and from where, was not found.

## The interact prompt

Read in the code unless marked.

1. The character states of the player call 97BF80. It calls the finder 97B4E0 with the player's position and direction.
2. The finder goes through the manager's object list and takes the nearest object that passes all tests.
3. If the pick changed, it calls 96F9D0 (manager, component, flag). That stores the pick and starts the prompt process 996A40.
4. The process fills in Prompt_0 and plays BuildOn. If nothing is in reach, the finder plays BuildOff and clears the pick.

Tests of the finder, besides those in `krypt-objects.md`:

- Distance: default 120 flat and 30 in height. The object or its asset can give other values.
- The object must be on the screen. Three points are tested: at its position, 110 above and 220 above. So the camera direction matters.
- Some objects need a free line from the player. A ray is used.
- Hammer objects need the player to face them within 80 degrees.
- Objects for the spear are not in this search. They have their own prompt.

Consequence: an object behind the camera gives no prompt, even at arm's length. Navigation help must turn the player until the object is in view.

### Kind of object

98C6D0 takes a component and returns a number. It only reads. The names come from the program's own list, and the script uses the same numbers. Decimal:

| Number | Name in the game |
|---|---|
| 0 | Kickable; also returned when nothing fits |
| 1 | Pullable |
| 2 | Climbable |
| 3, 4, 8 | GiveInventoryItem, PickupItem, AutoPickupItem |
| 5 | Spearable |
| 6 | Hammer |
| 7 | Liftable |
| 9 | Breakable |
| 10 | ChestOpenedWithHand |
| 11 | PlaceFatalityHead |
| 12 | KronicaChest |
| 13 | KronicaKiosk |
| 14 | Shrine |
| 15, 16 | LeverGrounded, LeverOnWall |
| 17 | Forge |
| 18 | KollectorStore |
| 19 | HeroGrabAmulet |
| 20 | HeroPlayCinema |
| 21 | UseItem |
| 22 | PullChain |
| 23 | CinemaControl |
| 24 | LootBody |

This list is not the asset's "type of use" list in `krypt-objects.md`. The two use different numbers.

### What the prompt says

- Normal: the action text, the price if there is one, and the button text.
- Kinds 13, 14, 17 and 18 (kiosk, shrine, forge, Kollector) use the Special layout: title and description.
- The spear prompt has only a button text. Its action and price texts are empty.
- Too expensive: the action text is emptied, the button text becomes the locked one, the state becomes Locked. The price stays.
- Locked by something else: the action text becomes a reason, the state becomes Locked.
- The reasons have their own texts for the dragon door, Goro's door, the garden door, the pendulum door and the three flame jet doors (mind, soul, heart). Other doors share one text. The fatality head door shows how many of how many.
- The price is a currency picture token plus a number. What the token looks like as text is not known.

### Is a hook reliable

- 96F9D0 is called once per change, with the component. Kind and price can be asked there with 98C6D0 and 98D4D0. Both only read.
- It is not called when the pick becomes empty. The finder does that itself.
- The simpler way is to read manager +938 in a per-frame hook that exists anyway. That sees both changes.
- The price function reads stored prices. It does not read what the player owns. The check "can the player pay", 97A120, does read the purse. Do not use it. Use the label Locked.
- None of the functions proposed here calls the ANTICHEAT marker directly.

Recommended: keep speaking the prompt from its texts, and add the kind from 98C6D0. "Chest, open, 5,000 Koins." If the texts come late or empty, the kind is still right.

## Hints and boxes

Read in the code and in the files.

- Timed hints: 9BBD90 (text key, number, delay, duration). 9BC360 stops a hint by number. The process writes the text to the BlindfoldPromptVis clip.
- Boxes: 9B7E20 shows a box with title, text and button. Used for key items and treasures. It should arrive as the normal message box, which the mod reads. Inferred.
- A second hint process, 9C5FC0, uses such a box.

| Hint | Starts | Stops | Delay |
|---|---|---|---|
| RunButton | not found | by itself | none |
| HammerCY | hammer received | gong struck | 18000 |
| BreakRaidenMeteor | a Raiden meteor appears | it is broken | 9000 |
| Key (garden key) | that meteor is broken | by itself | 150 |
| ErmacAmulet | amulet received | rockslide at the pit bottom cleared | 18000 |
| KenshiBlindfold | blindfold put on | blindfold off | 18000 |
| ScorpionSpear | spear received | armory gate opened | 300 |

At 60 steps a second, 18000 is five minutes. That the unit is a sixtieth of a second is inferred.

A useful extra for a blind player: the "stops" column is the game's own idea of the next step. A key "what next" could repeat the last hint at once, without the five minutes.

## Scripts

Format, read in the files. Our reader handles every script of the game.

- MKScript byte code with a header of 50 (hexadecimal) bytes, a function table, 8-byte operations and operands, strings and data.
- Function names are stored as text, with line numbers. Native functions are stored only as FNV-1 hashes. The program has a table from hash to function. Both programs have the same 32,011 hashes.
- The older reader for the other game does not fit.

What each file is:

- Krypt.mko: start-up, chests, levers, meteors, camera.
- KryptCharacter.mko: what the player does with each kind of object, and the deaths.
- KryptLaunch.mko: start of the Krypt and arrival by teleport. Its inside was not studied.
- KryptLootTables.mko: what chests give.
- BGND_Krypt_ShangTsungIsland.mko: the island. Doors, puzzles, monsters, key items, hints.
- BGND_Krypt_NavBO.mko and BGND_Krypt_LabyrinthTest.mko: test levels. The second is empty apart from its start block.

### Events

| Event | Where it shows |
|---|---|
| area entered | SetKryptAreaName, 9B3F40; two script functions for the pit do the same |
| gate, door or puzzle done | one function ending in "Reward" for each; about 35 |
| item received | reward function 9A4F40, then the slideouts |
| key item received | Award or Unlock functions, then the box |
| hazard kills the player | 9B1470 (manager, group, cause) |
| spider or ghost kills the player | the same, group "monster" |

- Causes: horizontal_saw, vertical_axe, spike_bed, squashed, fire, acid_bath, spider, ghost.
- A fall is handled in the program, not by this script call. See `krypt-movement.md`.
- Hazards warn only by picture and sound. No text or warning event was found.
- Teleport: only the arrival function in KryptLaunch was seen.

### Key items and what they open

| Item | Opens or allows | Level |
|---|---|---|
| Shao Kahn's hammer | the gong, breakable walls and objects | read in the files |
| Garden key | garden door; its hint starts when the first Raiden meteor is broken, so it probably drops there | inferred |
| Ermac's amulet | lifting: rockslide at the pit bottom, rubble | read in the files |
| Scorpion's spear | armory gate, spear targets | read in the files |
| Kenshi's blindfold | hidden objects | read in the files |
| Goro door key | Goro's door | name only, inferred |
| Pendulum door key | pendulum door | name only, inferred |
| MK logo key | dragon logo door | name only, inferred |
| Blaze's eternal flame | sacrifice puzzle | name only, inferred |
| Amulets of Raiden, Shinnok, Cetrion, Kronika | Elder God puzzle and others | name only, inferred |
| Skeleton key | skeleton key gates | read in the files |

- The full order of key items is not in these scripts. It was found later from the event graphs and guides: [krypt-unlocks.md](krypt-unlocks.md).
- The hints suggest hammer first. The rest of the order is not established.

## Other built-in help

- Voice: a random taunt of Shang Tsung is played after a death. Read in the files. It is a useful sign for a blind player.
- Sound: the slideout plays the sound event Krypt_Mini_Award. No sound for "object in reach" was found.
- The accessibility option for interaction cues exists. Its use was only seen in fight code. Whether it does anything in the Krypt is not known.
- Vibration: nothing specific to the Krypt was found by name.
- Lock-on: none found. The spear prompt picks its target itself.
- Waypoint, compass or radar: none found.

## Proposed changes to src/screens.cpp

In the form "movie | path", with what to do.

1. `ui_kr_HUD | TimeLocationMain.TimeLocation.KryptCoordinatesLabel.text`: never speak. Keep the two numbers as world X and Y. Written every fifth frame as "( X , Y )".
2. `ui_kr_HUD | TimeLocationMain.TimeLocation.KryptTimeLabel.text`: only on a key.
3. `ui_kr_HUD | ConsumableTimersVis.ConsumableTimerItem_#.ConsumableTimerText.text`: only on a key. Once when it appears and once on the label Blinking would also be useful.
4. `ui_kr_HUD | DeathScreenVis`, label BuildOn: say "You died". No text exists.
5. `ui_kr_HUD | KollectorStoreMain.ItemGrid.Item_#.NotEnoughResources`, label On: state "cannot afford". AlreadyOwned is handled.
6. `ui_kr_Map | MapVis`, label BuildOn, and `ui_kr_Map | MapVis.MapMain`, label Sector1 to Sector4: say "Map", the area name, and the sector as courtyard, hive, Goro's lair or pit.
7. `ui_kr_World | Prompt_#.ButtonHoldMeter`, label Locked: add "locked". If the action text is empty and there is a price, say "not enough" instead.
8. `ui_kr_World | Prompt_0`: add the kind of object before the texts. Prompt_1: add "spear", because only the button text is filled in there.
9. Currency tokens in `Prompt_#.currencyText.Text`: speak them as Koins, Soul Fragments, Hearts. Needs a log.

A trap in `src/reader.cpp`, read in our own code: every changed text of a movie makes a waiting announcement of the same movie wait longer. The coordinates, the clock and the timers change often and live in ui_kr_HUD, together with the inventory and the Kollector. They should be handled before that point.

Existing lines that look right: place name, blindfold prompt, slideouts, donation, chest refill, Kollector, all five prompt texts. Switching between the Regular and Special layouts is covered by `src/gone_parts.inc`.

## Addresses

Functions. Read in the code of MK11.exe. The second column was found by matching the instructions.

| What | MK11.exe | MK11_DX12.exe |
|---|---|---|
| Per-frame update of the Krypt | 9C1280 | 9C4290 |
| Write time, place, coordinates | 9C15D0 | 9C45E0 |
| Coordinates text setter | D7E3A0 | D815C0 |
| Place text setter | D7FE40 | D83060 |
| Time text setter | D82BD0 | D85DF0 |
| Set area, two names | 9B3F40 | 9B6F50 |
| Set map sector | 9B3E00 | 9B6E10 |
| Get map sector (manager) | 98D6F0 | 990700 |
| Uncover a map place | 9AFC00 | 9B2C10 |
| Map update | D76B70 | D79D90 |
| Camera rotation (camera, out) | E57B90 | E5AB80 |
| World position of an object (object, out) | 116A7F0 | 116BC90 |
| Call the finder | 97BF80 | 97EF90 |
| Finder | 97B4E0 | 97E4F0 |
| Set the offered object | 96F9D0 | 9729E0 |
| Prompt process | 996A40 | 999A50 |
| Spear prompt start, process | 97C0B0, 9BAC30 | 97F0C0, 9BDC40 |
| Kind of object | 98C6D0 | 98F6E0 |
| Price | 98D4D0 | 9904E0 |
| Can pay; do not use | 97A120 | 97D130 |
| Prompt: show, hide | D71840, D71800 | D74A60, D74A20 |
| Prompt: action, price text | D719C0, D71930 | D74BE0, D74B50 |
| Prompt: button text, locked | D71910, D71980 | D74B30, D74BA0 |
| Hint start, stop | 9BBD90, 9BC360 | 9BEDA0, 9BF370 |
| Hint process, with box | 9C5C70, 9C5FC0 | 9C8C80, 9C8FD0 |
| Message box | 9B7E20 | 9BAE30 |
| Blindfold prompt text, on or off | D7DE30, D7DED0 | D81050, D810F0 |
| Reward from a script | 9A4F40 | 9A7F50 |
| Slideout fill | D89020 | D8C240 |
| Death report (manager, group, cause) | 9B1470 | 9B4480 |
| Death screen show, hide | D713B0, D70CA0 | D745D0, D73EC0 |

Data:

| What | MK11.exe | MK11_DX12.exe |
|---|---|---|
| Krypt manager pointer | 34B07A0 | 34E02F8 |
| Map scale, 0.0268587 | 2651F80 | 2678810 |
| Map offset across, 506 | 2651F90 | 2678820 |
| Map offset down, 523 | 2651F94 | 2678824 |

- The map update holds the numbers 506 and 523 for this picture. The mod should calculate with X and Y and not with map points.
- Show and hide of the death screen are the same code apart from their texts. One pattern finds both. The higher address is "show" in both programs.
- No script studied here calls the death screen functions. Who calls them was not found. Reading the label does not depend on that.

## Byte patterns for possible hooks

Each was found exactly once in each program. Two question marks stand for any byte. The changes to `src/screens.cpp` need no new hook, except that the kind of object (point 8) needs a call on the game thread.

1. Set the offered object, 96F9D0 and 9729E0:
   `40 56 57 41 56 48 83 EC 50 48 C7 44 24 40 FE FF FF FF 48 89 5C 24 78 48 89 AC 24 80 00 00 00 45 0F B6 F0`
2. Kind of object, 98C6D0 and 98F6E0, to call:
   `40 53 48 83 EC 20 48 8B D9 48 8B 89 A8 00 00 00 48 85 C9 74 3C`
3. Price, 98D4D0 and 9904E0, to call:
   `48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 45 33 DB`
4. Set area, 9B3F40 and 9B6F50:
   `48 85 D2 0F 84 ?? ?? ?? ?? 57 41 56 41 57 48 83 EC 30 48 C7 44 24 20 FE FF FF FF 48 89 5C 24 50 48 89 6C 24 60 48 89 74 24 68 48 8B DA`
5. Hint start, 9BBD90 and 9BEDA0:
   `40 57 41 56 41 57 48 83 EC 40 48 C7 44 24 30 FE FF FF FF 48 89 5C 24 60 48 89 6C 24 68 48 89 74 24 70 41 8B F1`
6. Message box, 9B7E20 and 9BAE30:
   `40 55 56 57 41 54 41 55 41 56 41 57 48 8D 6C 24 E1 48 81 EC B0 00 00 00 48 C7 45 EF FE FF FF FF`
7. Death report, 9B1470 and 9B4480:
   `48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 83 B9 A0 0B 00 00 00`
8. Map update, D76B70 and D79D90:
   `48 8B C4 55 41 54 41 55 41 56 41 57 48 8D 68 A1 48 81 EC C0 00 00 00 48 C7 45 A7 FE FF FF FF 48 89 58 08`

The prologues were not checked against the mod's hook code.

## What is uncertain, and how one log would settle it

One walk of a few minutes, with the normal interface log, in either program:

1. Coordinates: does KryptCoordinatesLabel arrive as two numbers while walking? Walk forward, turn right, walk again. This also confirms the compass words.
2. Place names: the text at each area change.
3. Price: stand at a chest. The raw price text shows the currency token.
4. Too expensive: stand at a chest that costs too much. Expected: empty action text and the label Locked.
5. Special prompt: go to the forge or the Kollector. Expected: title and description.
6. Map: open it. Expected: BuildOn and one Sector label. This also shows whether the game pauses.
7. Death: step into a trap. Expected: BuildOn on DeathScreenVis.
8. Message box: pick up a key item. Expected: the normal message box movie.
9. Slideout: open a chest. Expected: the name of each item, once.

Not found:

- the translated area names and all other texts, because the text files are encrypted
- a function from position to place name
- who opens the map, and any quick travel
- any sound or vibration made for finding objects
