# Krypt: the map for a pathfinder

Researched 2026-12-19, from the game's files only. The game was not started. Both programs use the same files, so nothing here depends on DirectX 11 or 12.

## Result

The whole Krypt can be read from the installed game: floors, walls, doors, chests, levers, lifts, trigger areas and what opens what.
A test map made from it agrees with a real walk (log 6). A route planner on that map works.

## Files

| File in `Asset/` | Holds |
|---|---|
| `BGND_Krypt_ShangTsungIsland.xxx` (405 MB) | 89 sublevels: the surface, the pit, all objects, all event graphs |
| `Krypt_STI_GorosLair_Streamable.xxx` (50 MB) | walls and floors of Goro's Lair (GL) and the catacombs (GC); their objects are in the first file |
| `BGND_Krypt_ShangTsungIsland_ENG.xxx` and other languages | texts |
| `KRYPT_ScriptAssets.xxx`, `BGND_KRYPT_SHANGTSUNGISLAND_ScriptAssets.xxx` | scripts, see `krypt-interface.md` |
| `*.psf` | pictures and fine models. Not needed |

Sublevel names start with the region: CY courtyard, CS courtyard south, TR throne room, GT tunnel to the lair, GL lair, GC catacombs, PT pit top, PB pit bottom.
There is no ready-made navigation mesh in the files, and no ladders.

## Solid shapes

Read in the files.

1. 466 shapes are in `RigidBodyAsset` objects, each a Havok 2018.1 file. `tools/havok_tag.py` reads them all and makes triangles. Unit: metres. Axes are the same as in the game.
2. Doors, chests, lifts and some walls are actors of their own: actor, RigidBodyComponent, mesh, `RigidBodySetup`, shape.
3. Most walls and floors were merged when the level was built. Those actors carry `bIgnoreRigidBodyAsset`. The merged list is the map `CombineStaticRigidbodyInfo` in the data of each Level: shape, scale and matrix per piece, 11,932 pieces. The matrix has its w column first.
4. A body component without a shape stops nothing, as far as the files show. Inferred.

`tools/krypt_scene.py` puts everything in place: 18,555 bodies, 1.83 million triangles.

Which bodies stop the player: own actors with `bCollidesWithCharacter` or `bCollidesWithDefault`. Loose boards and the marks on chests do not. The merged lists have two keys, 100020 and 20020; both are taken as solid. Inferred.

Traps met on the way:

- Without point 3 three quarters of the walls are missing, and the map still looks plausible.
- The lair package uses meshes of the island package. Without following them, the catacombs have no floor.

## Checks

| Check | Result |
|---|---|
| Shape against the bounds of its own mesh | same axes and scale |
| Merged piece against its own actor | 3,521 of 3,732 within 1 cm. The others are 11 shapes, most with an offset of their own; my check left out its rotation. The file's matrix is used |
| 486 positions of the walk in log 6 | all have a modelled floor under them |
| The line of that walk | crosses one body: the broken door at (3163, 154). Opened before in that save. Inferred |
| Closest the player came to a wall | 28.3 cm, several times at the same wall: about the player's radius |
| 562 chests and spires | 558 have floor beside them with all doors open |
| Route planned from (827, 535) to the 2,400 Koin chest | 33 m. The real walk was 51 m with detours; the straight line is 31 m |

The numbers on the screen are world X and Y in centimetres. The height is not shown there.

## Walkable places

`tools/krypt_walkable.cpp` finds where a body of given radius, height and step can stand, and what is connected. Used: radius 28, height 170, step 35, slope 50 degrees, cells of 15 cm. Only the radius is measured. Steps of 25, 35 and 45 give the same regions and routes.

**The map cannot be made in one piece.** (The mod uses two: the surface with the pit, and the lair, joined by the lifts; step 40.) The game never has all sublevels loaded. Volumes in the level (LevelStreamingVolume) say which belong together:

| Where the player is | Solid sublevels |
|---|---|
| Surface | CY, CS, GT, PT, PB, TR, Vista |
| Goro's Lair and catacombs | GL, GC, GT |
| Pit bottom | PT, PB, GT, CS, Vista |

Put together in one map, rock of the courtyards fills the armory tunnel in the lair. That the levels left out are really gone is inferred from the volumes and from the fact that the tunnel is then free.

With every door and movable object taken away:

| Region | Size | Chests and spires | Reached from the others by |
|---|---|---|---|
| Surface: courtyards, throne room, hive, shrine, forge | 11,340 m² | 297 | |
| Goro's Lair, catacombs and armory | 6,990 m² | 206 | two lifts from the surface |
| Pit bottom | 535 m² | 16 | pit lift from the lair |
| Balcony over the courtyard | 370 m² | 10 | jail lift from the lair |

The other 33 chests and spires are on small places the test map does not join: ledges, spots behind rubble, or a floor too narrow for cells of 15 cm. Each needs a look.

With every door closed the map falls into about 45 named parts. So the state of doors must come from the running game.
One ledge at (-8677, -1042) is 176 cm above its surroundings: down only, unless a repaired bridge changes that.

## Lifts

Height of the platform in the files. A ride takes about 7 to 10 seconds:

| Lift | X, Y | Upper | Lower |
|---|---|---|---|
| Hammer room to lair | 4356, 222 | 2 | -4018 |
| Goro's door to lair | 8676, -4963 | -628 | -4241 |
| Jail to balcony | -6772, 2678 | -478 | -3626 |
| Lair to pit bottom | -5146, -2273 | -2202 | -3387 |

Several checkpoints send the event LowerAllLifts.

## Objects

1,541 objects with kind, position, rotation, starting state and reach. Kinds: `krypt-objects.md`. The asset gives the closed and the open mesh, so also the shape after opening.

- 489 chests of six kinds, 73 Ermac spires, 65 monks, 384 pots.
- 14 ground levers, 6 wall levers, 16 chains, 22 skeleton key gates, 13 hammer walls and doors, 25 head spikes.
- Hazards: 7 swinging axes, 6 pendulums, 3 smashers, 4 dragon flames.

### What opens what

In order of progress, with the key items: [krypt-unlocks.md](krypt-unlocks.md).

The event graphs (Kismet) say it exactly. Example: the lever at (647, -3724) moves the gate at (600, -4043) and calls DojoGateReward.

| Use this | Opens |
|---|---|
| two chests at (9442, -118) and (9452, 484) | the two doors of the start room |
| lever (647, -3724) | dojo gate |
| lever (3262, 1624) | bank gate |
| lever (4605, 2030) | bank vault |
| chain (-3309, -2738) | central gate |
| chain (-4404, -1958) | spiral gate |
| two lamps at (-3268, -6645) and (-3268, -5745), probably with the spear | drawbridge |
| Goro's door (4185, -5858) | the way to the lair lift |
| three levers at the dragon logo, (-5316 to -4953, -7260) | logo puzzle |
| three levers near (8988, -4670) | dragon puzzle |
| three levers near (-3900, -1570) and three amulets | Elder God gate |
| lever (-788, -13075) | statue of the sacrifice puzzle |
| four chains at (-1362 or -232, -9202 or -9752), with the blindfold | Kenshi chain puzzle |
| chain (-2349, 2199) | torture hall gate |
| chain (4846, -1365) | Kollector's room |
| chain (3801, -3458) | left gate of the antechamber |
| chain (-400, -6358) | way behind the throne, through the tunnel to the armory |
| chain (-4898, -5009) | armory door, from inside |
| chain (-6507, -13779) | way out of Kenshi's room |

52 plain wall pieces are also switched by events, mostly lift doors. `tools/krypt_scene.py` and the event graphs give the full list.

## Places with names

- 79 spots named by the level's own map fog (event RevealFOWLocation): Dojo, Bank, Garden, Forge, Armory and so on, with exact boxes.
- 34 area names (SetKryptAreaName) with exact boxes of their trigger areas, many at doorways. These are the names the game shows.
- 9 checkpoints with the point the player returns to.

These are good targets for a list "go to". The spot names are internal, so spoken names would have to be written by us.

## Not settled

- The player's height, step height and steepest slope. They can be read once from the running game (addresses in `krypt-movement.md`).
- Which doors are open in a save. The live object list has the state (`krypt-objects.md`); not yet read in the game.
- Moving hazards: positions are known, safe moments are not.
- Timed chests that appear at changing places: live list only.
- Four spires without floor beside them. Spires are lifted from up to 4 m away, so that may be normal.
- The walk covers only the start, the courtyard and one corner. The other regions are checked against the files alone.

## How to ship it

The map is game data. It must not go into the repository or a download.

The mod makes the map on the player's own PC from the installed game, once, and keeps the result beside the mod. It needs the game's own `oo2core_5_win64.dll` for unpacking, as `tools/unpack.cpp` does. Live state (doors, chests, lifts) comes from the running game, and a few live rays check the next steps.
Done on 2026-12-19: the C++ readers are in `src/krypt/`, see [krypt-navigation.md](krypt-navigation.md).

## Do it again

1. Unpack both packages with `tools/unpack.cpp` into `private/krypt/objects/unpacked/`.
2. `krypt_scene.py private/krypt/scene.npz ISLAND.xxx LAIR.xxx` (needs numpy).
3. Write the triangles of one group of sublevels as plain floats and run `krypt_walkable IN OUT 28 170 35 50 15`.
