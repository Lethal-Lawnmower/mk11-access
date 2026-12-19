# Krypt: the world and its objects

Date: 2026-12-19. Static reading of both programs, the level packages and the island script. Nothing here has been seen in a running game.

How to read this file:

- "Read in the code" means the instructions say so.
- "Read in the files" means the level packages or scripts hold it.
- "Inferred" means a conclusion from names or context.
- Addresses are offsets from the start of the program image. All numbers in address and offset tables are hexadecimal.
- The player, camera, walls and floors are in `krypt-movement.md`.

## Short answer

1. One array lists every object the player can use. It hangs on the Krypt manager. No hook is needed to list the objects.
2. Each entry gives its position, kind, state, flags, price and a fixed name that also exists in the level files.
3. The game keeps the text of the current area name, already translated. That is the answer to "where am I".
4. The level files hold the place and kind of all 1541 placed objects. Our tools can read them.
5. The game already picks the object it offers to the player. That pick can be read.
6. No readable name exists per object. The game only has the action text, such as "open" or "pull". The mod needs its own words for the kinds.
7. No walkable-area or path data was found.

## Addresses

Data. Read in the code of both programs.

| What | MK11.exe | MK11_DX12.exe |
|---|---|---|
| Krypt manager pointer, null outside the Krypt | 34B07A0 | 34E02F8 |
| All registered Krypt components, array | 34B21C0 | 34E0538 |
| Krypt component class pointer | 363BEB0 | 3673AA8 |
| Name table pointer | 363E388 | 3675E78 |
| Serial table, already known to the mod | 363E4B8 | 3675FA8 |

Functions. The instructions and the offsets inside them are the same in both programs, apart from addresses and a thread-storage number.

| What | MK11.exe | MK11_DX12.exe |
|---|---|---|
| Manager constructor | 96A1D0 | 96D210 |
| Krypt setup | 994970 | 997980 |
| Object enters the world | 9951E0 | 9981F0 |
| Object leaves the world | 9AB3F0 | 9AE400 |
| Volume added | 9A20A0 | 9A50B0 |
| Volume removed | 9A4320 | 9A7330 |
| Keypoint added | 9A1DD0 | 9A4DE0 |
| Keypoint removed | 9A4220 | 9A7230 |
| Pick the object to offer | 97B4E0 | 97E4F0 |
| Set the offered object | 96F9D0 | 9729E0 |
| Fill in the prompt | 996A40 | 999A50 |
| Kind of use (component) | 98C6D0 | 98F6E0 |
| Price (component, out currency, out amount) | 98D4D0 | 9904E0 |
| Roll price and loot; changes data, never call | 982800 | 985810 |
| Set state (component, state) | 9BDE60 | 9C0E70 |
| Object was used or opened (component, ...) | 9A3C00 | 9A6C10 |
| Set area name, script, two names | 9B3F40 | 9B6F50 |
| Set area name, script, one name | 9B4120 | 9B7130 |
| Set area name, level sequence | 9B41C0 | 9B71D0 |
| Get translated text (section, key, 0) | 1188EC0 | 118A3B0 |
| Find component of a class (actor, class) | 1995400 | 19C2D60 |

Class tables, for checking what an actor is.

| Class | MK11.exe | MK11_DX12.exe |
|---|---|---|
| Krypt static actor | 2783B88 | 27AA468 |
| Krypt moving actor (Interp) | 27828C0 | 27A91A0 |
| Krypt skeletal actor | 2783608 | 27A9EE8 |
| Krypt volume | 2785248 | 27ABB28 |
| Krypt keypoint | 2781928 | 27A8208 |
| Krypt tower keypoint | 2784398 | 27AAC78 |
| Krypt component | 2780840 | 27A7120 |
| Krypt visual asset | 2780A60 | 27A7340 |

## Manager offsets

Read in the code unless marked. An array is a pointer, a 32-bit count at +8 and a 32-bit capacity at +C.

| Offset | Meaning |
|---|---|
| +0 | array of Krypt actors: the list to use |
| +7D0, +7D8 | list of skeletal objects, 10 bytes each (pointer, index, serial), and its count; probably monsters and other characters, inferred |
| +840 | nearest usable actor |
| +8C8 | array of Krypt components |
| +908 | array of volume actors |
| +928 | array of keypoints |
| +938 | actor offered to the player now, or null |
| +B98 | text key of the current area; its length is at +BA0 |
| +BA8 | pointer to the translated name of the current area, 16-bit characters |
| +BB0 | array of area name keys |
| +D08 | prompt screen: pointer, then index and serial |
| +D18 | Krypt HUD screen: pointer, then index and serial |
| +1078 | map sector: 0 courtyard, 1 hive, 2 Goro's lair, 3 pit |

## Actor offsets

Read in the code.

| Offset | Meaning |
|---|---|
| +D8, bit 3 (value 8) | hidden |
| +118 | position, 3 floats |
| +124 | rotation: pitch, yaw, roll; 65536 is a full turn |

| +78 | array of the actor's components, pointers |
| +80 | their count, 32 bits |

To get the Krypt component, walk that array. Take the one whose class, at component +60, is the Krypt component class. If it is not, follow the parent class at class +70 until null. The game's own find function does exactly this. Read in the code.

## Component offsets

Read in the code unless marked.

| Offset | Meaning |
|---|---|
| +40 | the actor |
| +A8 | pointer to the visual asset; null means no known kind |
| +B8 | first state, 1 byte |
| +D0 | flags, 32 bits, see below |
| +134, +138 | own use distance, flat and vertical; -1 means the asset's |
| +148, bit 0 | must be set, or the object cannot be used |
| +19C | place to stand or use, 3 floats |
| +1D0 | pointer to the fixed-price record, or null |
| +1D8 | fixed name of the object, see "Identity" |
| +2E0 | has been opened, 1 byte |
| +490 | price in koins |
| +4C0 | price in souls |
| +4F0 | price in hearts |
| +520 | current state, 32 bits |

State numbers: 0 opened, 1 closed, 2 to 9 special states 1 to 8. Names are read in the code. There is no separate "available" or "hidden" state. Hidden is the actor bit, or bit 0 of +148 being clear. In the files, 51 objects start in special state 1. They look like objects that something else must unlock. Inferred.

Useful flag bits at +D0:

| Bit | Meaning |
|---|---|
| 1 | shows a prompt |
| 2 | can be found with Kenshi's blindfold |
| 3 | hidden during blindfold mode |
| 4 | can be speared |
| 5 | can be lifted |
| 6 | needs a skeleton key |
| 8 | hidden until the main gong is hit |
| 9 | can be broken |
| 13 | can be refilled |
| 19 | usable while hidden |

## Visual asset offsets

Read in the code unless marked.

| Offset | Meaning |
|---|---|
| +80 | asset name, such as Krypt_Chest_01 |
| +B8 | type of use, 1 byte, see "Kinds" |
| +650 | key of the action text |
| +658, +65C | use distance, flat and vertical |
| +664, bit 0 | switched off after use |

Action text: look up the key at +650 in section "Krypt". Section "KryptSpecialInteract" holds a second text, shown for some kinds. The prompt does exactly this. The result has 16-bit characters. Call only on the game thread.

Names such as the asset name are 32-bit numbers. The text is at (name table + number times 8), then +10, plain characters.

## Kinds of objects

The asset type gives the kind. Names are read in the code. Counts are placed components, read in the files.

| Type | Name in the game | What it is |
|---|---|---|
| 0 | Kickable | normal chests, see below |
| 1 | Pullable | things to pull |
| 2 | Climbable | trees and other climbs |
| 3, 4, 7 | GiveInventoryItem, PickupItem, AutoPickupItem | items to take |
| 5 | Hammerable | gongs and things to hit with the hammer |
| 6 | Liftable | Ermac statues, rubble; needs Ermac's amulet (inferred) |
| 8, 9, 10 | Connector types | doors and passages |
| 11 | Breakable | pots, skeletons, weak walls |
| 13 | PlaceFatalityHead | 25 spikes or heads |
| 14 to 17, 31 to 40 | Custom | various, among them items to inspect |
| 18 | KronicaChest | Kronika chest |
| 19 | KronicaKiosk | Kronika kiosk |
| 20 | Shrine | shrine |
| 21, 22 | LeverGrounded, LeverOnWall | levers |
| 23 | Forge | forge |
| 24 | KollectorStore | the Kollector |
| 25 | HeroGrabAmulet | takes an amulet |
| 26, 29 | Cinema types | starts a scene |
| 27 | UseItem | special doors that need an item |
| 28 | PullChain | chains |
| 30 | LootBody | bodies to search |

- Type 12, ChestOpenedWithHand, exists but no placed asset uses it. Read in the files.
- Chest assets 01 to 06 store no type in the files. No other default was seen, and type 0 leads to the same use number as type 12 (hex A, the chest). So type 0 means "chest" here. Inferred.
- Chest families by asset name: 01, 02, 03 normal (388 placed); 04 Scorpion's spear; 05 Shao Kahn's hammer; 06 Kenshi's blindfold (62). The names behind 04 to 06 are inferred from other assets.
- Ermac chests are the asset Ermac_Spire_01 (73 placed).
- Pots: 384 placed, in four assets.

The kind function (98C6D0) gives a smaller set. It also takes the record and flags into account, so it is better than the type alone. It only reads. Numbers in hexadecimal:

- 1 pull or door, 2 climb, 3 and 4 take, 5 spear, 6 hammer, 7 lift, 9 break.
- A chest, B fatality head, C Kronika chest, D kiosk, E shrine, F ground lever, 10 wall lever.
- 11 forge, 12 Kollector, 13 amulet or inspect, 14 scene, 15 use item, 16 chain, 17 controlled scene, 18 search body.
- 0 none.

Objects not covered by this list:

- Hazards: swing axes, pendulums and smashers exist in the files as moving objects. Nothing was found that marks an object as dangerous.
- Ladders: a KryptLadder class exists. How to list live ladders was not found.
- Buried items: a class for them and the action text "dig up" exist. The record flag value 2 is probably "buried". Inferred.
- Characters such as zombies, spiders and Reptile are started by the script. They are not in the component list.
- Tower keypoints: none is placed in the level. Their use was not found.
- KryptTimedChestEventObj and MK11KryptDataMap: their role was not worked out.

## What can be used now

Read in the code, in the function that picks the object. An object is offered when all of these hold:

1. The actor is not hidden, or flag bit 19 is set.
2. Opened (+2E0) is 0.
3. Flag bit 1 is set.
4. State (+520) is 1.
5. Bit 0 of +148 is set.
6. The player is within the flat and vertical use distance.

The function makes further checks for spear, hammer, breakable and fatality-head objects. For a list of what is around, checks 1, 2 and 5 are enough to drop dead objects. State 2 or higher should be spoken as "locked" only after a log has shown that it means that.

## Price

Read in the code.

- The price comes from the record if there is one, otherwise from the three component fields.
- Currency: 1 koins, 2 souls, 3 hearts.
- Record: +8 flags, +C currency, +10 amount, +18 reward. Record flag 8000 means no price.
- Without a record, price and loot are rolled when the prompt appears, or when the object is refilled. They are then kept in the save. Before that, the fields say nothing.
- So a price can be spoken for a chest in front of the player. It cannot be promised for a distant one.
- A discount can apply to normal and Kronika chests: the float at manager +E1C is the share taken off.
- The price function only reads, so calling it is the safest way. It returns false when there is no price.

## Identity

- The fixed name is "sublevel..actor", with two dots. Example: `Krypt_STI_CY_Design..MK11KryptStaticActor_166`.
- All 1541 names are unique. All 192 fixed-price records in the island script use a name that exists in the level. Read in the files.
- It is therefore a safe key for our own notes, for example "this chest is in the courtyard cave". Never speak it.

## What the files hold

Read in the files.

- The main island package holds the whole island in 89 sublevels.
- 1541 components: 1432 on static actors, 55 on moving actors, 54 on skeletal actors.
- For each: position, rotation, asset, flags, distances, first state and linked objects.
- 131 visual assets, 271 volumes, 12 keypoints. The three Krypt keypoints belong to the Kollector and to Smoke.
- The Goro's lair extra package holds the walls and floors of the lair and the catacombs. Corrected 2026-12-19: an earlier version said "only art". See [krypt-map.md](krypt-map.md).
- The other script packages hold no placed components that matter here.
- 59 components can be speared, 82 are found with the blindfold, 22 need a skeleton key.
- The level files do not hold the price or loot of normal chests. The island script has fixed prices or rewards for 192 objects.
- Letters in the sublevel names give a rough region. CY is courtyard and GL is Goro's lair. The others are in [krypt-map.md](krypt-map.md).

Our tools can make a list of places from the installed game on the user's computer. Such a list is game data. It must stay out of the repository.

Changes at run time:

- Kronika chests and Kollector visits appear at set places, started by the background script, with online and offline versions. Read in the files.
- Which place is active is decided at run time. Not found in the files.
- Opened, refilled and moved objects differ from the files.
- Spawned chests are components too, so they should appear in the same array. Inferred.

Use the live array as the truth. Use the files only for extra knowledge.

## Where am I

Read in the code and files.

- 83 volumes set the area name when the player enters, 12 when the player leaves. Level sequences can set it too.
- The script sends a key such as `AreaCourtyard`. The game looks it up in section "Krypt" and stores the text at manager +BA8. The HUD shows it.
- The island script lists 34 keys. A few volumes use further keys.
- At the start the text is the one for `AreaUnknown`.
- The volumes are trigger boxes, many at doorways. They are not outlines of areas. So the name of a distant place cannot be read from them. The current one can.
- The translated texts are in an encrypted file. It was left alone. The running game gives the text.
- 80 volumes uncover part of the map and carry finer internal names, such as a gong or a door. These are landmarks for our own notes. They are not translated text.

Proposal: read +BA8 in the player update. Speak when the pointer or key changes, and on request. Add the sector from +1078.

## Path data

- No navigation mesh, path node or link was found among the objects in the two level packages. Read in the files.
- The binary part of the level objects holds the merged walls and floors. Read on 2026-12-19, see [krypt-map.md](krypt-map.md).
- The collision shapes can be read completely. A map for a pathfinder can be made from them; live rays (see `krypt-movement.md`) are for the next few steps.
- The volumes and their links could serve as a hand-made area map. Not tried.

## Hooks

Polling from the player update in `krypt-movement.md` is enough for everything above. It is the recommended way. These hooks are options only. None of them calls the routine marked ANTICHEAT. Each pattern matches one place in each program, at the start of the function. Two question marks mean any byte.

Set the offered object (manager, actor, flag):

`40 56 57 41 56 48 83 EC 50 48 C7 44 24 40 FE FF FF FF 48 89 5C 24 78 48 89 AC 24 80 00 00 00 45 0F B6 F0`

Object was used or opened (component, ...):

`4C 89 4C 24 20 44 88 44 24 18 88 54 24 10`

Set state (component, state):

`40 53 56 57 48 83 EC 30 8B DA 48 8B F9`

Object enters the world (component):

`40 56 57 41 56 48 83 EC 40 48 C7 44 24 20 FE FF FF FF 48 89 5C 24 60 48 89 6C 24 70 48 8B F9`

Object leaves the world (component, actor):

`48 89 5C 24 10 56 48 83 EC 20 48 8B 1D ?? ?? ?? ??`

Set area name, script, two names:

`48 85 D2 0F 84 ?? ?? ?? ?? 57 41 56 41 57 48 83 EC 30 48 C7 44 24 20 FE FF FF FF 48 89 5C 24 50 48 89 6C 24 60 48 89 74 24 68 48 8B DA`

Set area name, script, one name:

`48 85 D2 0F 84 ?? ?? ?? ?? 56 48 83 EC 20 83 7A 08 00`

Set area name, level sequence:

`48 89 5C 24 08 57 48 83 EC 20 48 8B 05 ?? ?? ?? ?? 48 8B F9 44 8B C2`

## Reading safely

- Read only on the game thread, inside the player update, with the manager not null and the ready byte set.
- Check each count: not negative, not above 4096, not above the capacity. Check each actor's class table before reading further.
- Do not keep actor pointers between frames. Objects can leave when a sublevel unloads. Keep the fixed name instead.
- A failed check means silence and a log line.

## What is uncertain, and how one live log would settle it

Log on entering the Krypt and every two seconds: the number of actors, the area key and text, the sector, the offered actor, and the ten nearest actors. For each actor: fixed name, asset name, type, kind, state, opened, flags, hidden bit, bit 0 of +148, distance and the three prices. Then do this:

1. Stand still after entering. If the count is near 1541, far objects are in the array. If it is much lower, only loaded sublevels are.
2. Walk up to a normal chest. This settles the chest type, when the price appears, and whether the offered actor is the right one.
3. Open it. This settles what opened, state and the array do afterwards.
4. Walk up to a closed door or another locked object. This settles what states 2 and higher mean.
5. Break a pot, leave and come back. This settles refilling.
6. Walk through two areas. This settles that the key, the text and the sector change together.
7. Compare three positions with the level files. This settles that the files and the live world agree.
8. Stand near a monster. This settles what the list at +7D0 holds.

Not established at all: a danger mark for hazards, a live list of ladders, how timed chests choose their place, and the meaning of tower keypoints.
