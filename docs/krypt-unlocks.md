# Krypt: what opens what, in order

Researched 2026-12-19: six guides from 2019 and 2020 (links at the end), each claim compared with the game's files. Nothing here was tried in the game.

How sure:

- **files**: read in the event graphs, object list or scripts of the installed game.
- **both**: guides and files agree.
- **guides**: guides only. Mostly things that happen outside the Krypt, which its files do not show.

Coordinates are the numbers shown on the screen (X, Y).

## Main path

Each step needs the ones before it.

| Step | Do | Where | Result | Sure |
|---|---|---|---|---|
| 1 | Open the two free chests | (9442, -118), (9452, 484) | doors of the start room | both |
| 2 | Take Shao Kahn's hammer | (4382, 200) | breaks weak walls, hits gongs | both |
| 3 | Break the door behind it | (3137, -132) | courtyard | both |
| 4 | Break the weak wall left in the courtyard | (827, 3812) or (-834, 3910) | first gong | both |
| 5 | Hit the first gong | (-19, 5282) | doors at (-3145, 200): forge, mountain pass, shrine | both |
| 6 | Warrior Shrine: a meteor falls; break it | about (896, -6085) | Gem of the Living | guides |
| 7 | Hit the second gong | (1128, -8564) | doors at (15, -2913): short way back to the courtyard | both |
| 8 | Use the gem on the garden door, left of the first gong | (1637, 5261) | gardens | both |
| 9 | Break the round door in the gardens | (5277, 3506) | vault | both |
| 10 | Pull the vault levers | (3262, 1624), (4605, 2030) | bank gate and vault | both |
| 11 | Take the Cracked Horn of Motaro | (4619, 1480) | key for Goro's door | both |
| 12 | Use the horn on Goro's door | (4185, -5858) | cave and lift to Goro's Lair | both |

## Goro's Lair: three tools, any order

| Tool | Way | Where | Use | Sure |
|---|---|---|---|---|
| Scorpion's spear | chain behind Goro's throne (-400, -6358), tunnel, armory | (-7186, -5261) | pulls bodies, lamps and the drawbridge. The lamp (-5155, -5215) opens the armory door for the way back | both |
| Kenshi's blindfold | right of the throne, through the jails | (-8884, -12787) | shows hidden walls, chains and chests; costs soul fragments. The way out is the hidden wall (-7619, -13322), then the chain (-6507, -13779) | both |
| Ermac's amulet | left of the throne: chain (-421, -1095), dining hall, upstairs, chain (-2201, -1874), lift | pit bottom, body near (-7816, -4025) | opens soul spires, lifts rubble, repairs the bridge. Lift the rockslide (-6400, -5200) there | both |

## Side areas

| Area | Needs | Where | Sure |
|---|---|---|---|
| Dead Woods | hammer | weak wall (4907, -785) in the palace entrance | both |
| Dojo | blindfold and hammer, then the lever | hidden wall (2716, -4778), lever (647, -3724) | both |
| Balcony over the courtyard | blindfold and hammer | hidden wall in the jails, then the jail lift (-6772, 2678) | both |
| Bridge over the pit | Ermac's amulet, 2,000 soul fragments | (-8685, -1395) | both; price: guides |
| Wooden bridge | logo puzzle, then the spear on two lamps | (-3268, -6645), (-3268, -5745) | both |
| Chest behind four chains | blindfold for three of the chains | (-1362 or -232, -9202 or -9752) | both |
| Torture halls, then Kytinn Hive to the right | skeleton key | back left corner of the dining hall | guides; the gates are in the files |
| Goro's fortress | Raiden's staff | pendulum door (5367, 4927) | both |
| Vault of the One Being | Mind, Soul and Heart of the One Being | door with three slots (3544, -6248) | both |
| Mountain pass door | Dragon Amulet | dragon logo door (-5012, -2077) | both |
| Behind the three amulets | amulets of Shinnok, Cetrion and Kronika | wheels near (-3700, -1075) | both |
| Throne room, first door | 10 heads on the spikes | (10648, 185) | both |
| Throne room, second door | 15 heads | (12709, 1535) | both |
| Throne room, third door | 25 heads | (11810, -1003) | both |

There are 22 skeleton key gates. Keys come from chests at random (guides).

## Where the special keys come from

Mostly outside the Krypt, so the files of the Krypt do not confirm it.

| Key | Source |
|---|---|
| Mind, Soul, Heart of the One Being | 10 Fatalities, 10 Brutalities, 10 Mercies in towers |
| Amulet of Earthrealm's Protector | tutorial in the Towers of Time. One guide says from a chest |
| Raiden's staff | that amulet on the broken Raiden statue, (1003, -7059) in the files |
| Dragon Amulet | chest for 20,000 Koins in Goro's fortress, (7436, 3102) |
| Heart of Blaze | chest for 80,000 Koins in the vault of the One Being, (2345, -9119). Used in the Sacrifice |
| Shinnok's amulet | made in the forge from three items |
| Cetrion's amulet | Cetrion's head on its spike |
| Kronika's amulet | any gift at the shrine (-3563, -7229) |
| A head | Fatalities against that fighter in towers. Most guides say 50, one says 25 |

## Puzzles, solved from the files

Both were worked out from the counters in the event graphs, starting from the state in the files.

**Dragon logo**, lower courtyard. Lever (-5316, -7260) twice, lever (-4953, -7260) once, never the middle one. The order does not matter.
The names in the files call the first one the right lever. SegmentNext and Gosunoob say the same. GamingBolt and Accelerated Ideas say each once, which does not fit the files.

**Body pillar**, Dead Woods. Levers: right (9119, -4398), middle (8988, -4670), left (8859, -4941).

1. Right once, middle twice: one gate opens.
2. Left once: the other gate opens.

This never passes the skeleton, which starts the fire trap. Gamepressure's solution for the second gate (left, right, middle twice) ends in the same state.
Not known: whether the script InitializeDragonPuzzle changes the start, and whether the levers still work right after the first gate.

**The Sacrifice** (-788, -13075). Lever, put the Heart of Blaze into the cage, lever again, spear on the cage (guides; the parts are in the files).

## For the pathfinder

- A step counts as done when the live object says so, not when this list says so.
- The level itself checks "interact activated" per object when a save is loaded (event KryptRestoreState). The same state should be readable from the live object list. Not yet tried.
- Keys held are a second question: where the game keeps them was not looked for.

## Sources

- https://www.powerpyx.com/mortal-kombat-11-krypt-walkthrough/
- https://gameranx.com/features/id/173489/article/mortal-kombat-11-the-komplete-krypt-guide-how-to-solve-every-puzzle-unlock-every-area/
- https://gamingbolt.com/mortal-kombat-11-krypt-guide-all-key-item-locations-and-puzzle-solutions
- https://www.accelerated-ideas.com/news/mk11-krypt-key-items-puzzle-guide.aspx
- https://www.gamepressure.com/mortal-kombat-11/krypt/z3c29e
- https://www.pcgamesn.com/mortal-kombat-11/krypt-walkthrough
- Only as search summaries: https://segmentnext.com/mortal-kombat-11-krypt-walkthrough-guide and https://www.gosunoob.com/guides/mortal-kombat-11-lever-puzzles/ (logo puzzle), https://gamingbolt.com/mortal-kombat-11-guide-how-to-open-shang-tsungs-throne-room/amp (heads)
