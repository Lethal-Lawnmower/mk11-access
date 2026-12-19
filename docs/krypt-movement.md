# Krypt: the player and movement

Date: 2026-12-19. Static reading of both programs. Nothing here has been seen in a running game.

How to read this file:

- "Read in the code" means the instructions say so.
- "Inferred" means a conclusion from names or context.
- Addresses are offsets from the start of the program image. The first is MK11.exe, the second MK11_DX12.exe.
- 53 of the 55 functions compared are instruction for instruction the same in both programs, object offsets included. The camera update 9C31E0 differs only in a thread-storage offset. EnterMode 985F70 differs slightly near its start and was not compared further.
- Object offsets below are the same in both programs.

## Short answer

1. The Krypt is running when the Krypt manager pointer is not null and the "Krypt ready" byte is 1.
2. The player object hangs on the manager. Position, camera, stick, movement state and facing can all be reached from it.
3. The game has its own ray function. The Krypt uses it on the player for floor finding, landing and camera work. It is suitable for detecting walls, drops and openings.
4. No navigation mesh, path graph or pathfinder was found in the program.
5. Best single hook: the per-frame update of the Krypt player object.

## Is the Krypt running

All read in the code.

| What | MK11.exe | MK11_DX12.exe |
|---|---|---|
| Krypt manager pointer | 34B07A0 | 34E02F8 |
| Krypt ready, one byte | 34B07A9 | 34E02F6 |
| Game object pointer, already known to the mod | 34B4E20 | 34E4CC0 |
| Serial table, already known to the mod | 363E4B8 | 3675FA8 |
| Game mode class table (mode number 0x15, name GM_KRYPT) | 25D73F0 | 25FDAA0 |
| EnterMode | 985F70 | 988F80 |
| ExitMode | 986EE0 | 989EF0 |
| Krypt setup | 994970 | 997980 |
| Krypt start, sets the ready byte at its end | 997950 | 99A960 |
| Krypt end, frees the manager and zeroes the pointer | 97E110 | 981120 |

- The ready byte is cleared in setup and again at exit.
- The order of the two globals differs between the programs. Do not work out one from the other.

## Reaching the player and the camera

Read in the code. Both are weak handles: pointer, index, serial. The index must be below 0x1770, and the entry in the serial table must equal the serial. Otherwise treat the object as gone.

| Object | Pointer | Index | Serial |
|---|---|---|---|
| Current player | manager + C88 | manager + C90 | manager + C94 |
| Camera | manager + CE8 | manager + CF0 | manager + CF4 |

| Function | MK11.exe | MK11_DX12.exe |
|---|---|---|
| Get player (manager, flag), checks the handle | 98D910 | 990920 |
| Get camera (manager, flag), checks the handle | 98D2F0 | 990300 |
| Player class table (MK11KryptThirdPersonPlayerObj) | 25D6E00 | 25FD4B0 |
| Camera class table (MK11KryptCameraObj) | 25D70D0 | 25FD780 |

The first-person player class (tables 25D6710 and 25FCDC0) exists. Krypt setup creates the third-person object. No use of the first-person one was found.

## Units and axes

- Z is up. Read in the code: the up vector is (0, 0, 1), and floor rays go down in Z.
- Physics multiplies lengths by 0.01. Read in the code. Havok works in metres, so one game unit is one centimetre. Inferred.
- Angles are whole numbers, 65536 for a full turn. Order in memory: pitch, yaw, roll.
- Forward is (cos yaw, sin yaw). Right is (minus sin yaw, cos yaw). So growing yaw turns right. Read in the code.
- No compass was found in the code read here. Which world direction is north on the map is not established.

## Player offsets

Read in the code unless marked.

| Offset | Meaning |
|---|---|
| +20 | pointer to the world actor |
| actor +118 | position, 3 floats, at the feet |
| actor +124 | rotation, 3 whole numbers |
| +250 | skeletal mesh component |
| +2C8, +2CC | move stick X and Y, after the dead zone |
| +2D0, +2D4 | look X and Y |
| +2E8 | "run" button held; meaning inferred |
| +2FC | hammer swing button |
| +300 | inventory button |
| +304 | spear button |
| +308 | blindfold button |
| +318 | bury menu button |
| +31C | input allowed; 0 means switched off, for example by a level script |
| +324 | how far the stick is pushed, 0 to 1 |
| +450 | pointer to the character state block |
| state block +1A8 | pointer to the current character state; the first function in its class table returns its name |
| state block +E4 | move speed blend, 0 to 1 |
| +558 | activity number, see below |
| +5F0 | last position, 3 floats |
| +6E0 | frame number when falling began, 0 when not falling |
| +6E8 | frames with the stick moved |

- There is no speed value in units. Use the change in position between frames.
- Movement is driven by the animation, then moved by a Havok character controller. Partly inferred. So a pushed stick with no change in position suggests a wall.

### Controls

Read in the code: 994390 in MK11.exe fills the fields from the button code, every frame, and only while input is allowed.

| Button code | Pad | Field |
|---|---|---|
| 8000 | R2 | +2E8 run, held. Also +2F8 |
| 40 | Cross | +2FC |
| 4000 | R1 | +300 inventory |
| 10 | Square | +304 spear |
| 80 | Circle | +308 blindfold, and +314 |
| 20 | Triangle | +2EC, +2F0 |
| 4, 8 | left, right | +30C, +310; no reader found in the Krypt's code |
| 800 | L2 | not here; the wallet on the screen names it (log) |
| 400 | L1 | only when the byte 34B07BD is set: then a press of L1 switches running instead of holding R2. Off by default as far as seen; what sets it is not known |

So **L1 is free**, and the mod uses it for the navigation list.

### Facing

- The game takes the facing from a skeleton point named "position_locator". Its own map arrow does this. Read in the code.
- Ready function (player, out rotation): 98F5E0 and 9925F0. Call it only on the game thread.
- The actor rotation at +124 is written on teleport. Whether it follows while walking is not established.

### Activity number at player +558

Read in the code unless marked.

| Number | Activity |
|---|---|
| 0 | not started |
| 1 | free: standing or walking |
| 2 | climbing |
| 3 | spear throw; also set by other interactions (inferred) |
| 4 | hammer swing |
| 5 | putting the blindfold on |
| 6 | taking the blindfold off |
| 7 | waiting for the open-item meter; the stick is zeroed |
| 8 | reacting, for example to being hurt (cause inferred) |
| 9 | inventory |
| A | confirmation box or loot check |
| B | forge menu |
| D | Kronika kiosk or shrine |
| E | Kollector store |
| F | reward being handed out (inferred) |
| 12 | using an item |

Numbers 10 and 11 are tested by the game, but their meaning was not found. C was not seen.

### Falling, dying, cutscenes

- Falling: the update compares heights between frames. A drop of more than 15 units per frame, lasting more than 90 frames, sends the player back to the checkpoint. Read in the code.
- Return to checkpoint: 9A04D0 and 9A34E0. It works on the player object.
- Death: there is no "dead" flag among the fields examined. A function that sends the Krypt death report, with place and cause, is called from the level script: 9B1470 and 9B4480. It is a possible signal for "you died". It must only be observed, never called.
- Cutscene: the state name KryptCharacterState_ForcedCinemaControl marks one kind. Whether it covers all cutscenes is not established. Input allowed (+31C) being 0 is a second sign.
- Ladders: a KryptLadder class exists. The climbing states are KryptCharacterState_Climbing and ClimbingIdle. Whether ladders use the same states as trees is not established.

## Camera offsets

Read in the code, from the camera object.

| Offset | Meaning |
|---|---|
| +2D0 | view direction, 3 floats |
| +2E8 | position, 3 floats |
| +300, +304, +308 | pitch, yaw, roll |
| +318 | distance to the player |
| +428 | point the camera looks at, 3 floats |

## From stick to movement

Read in the code.

- The stick is relative to the camera's yaw only. Pushing up walks away from the camera.
- The character turns toward the wished direction. Turns over 45 degrees restart the start-moving animation.
- The stick is read only with activity number 1, or 10 in hex. It is ignored while a menu or popup is open.
- For speech, "ahead" should therefore mean the camera's yaw when explaining where to push the stick. The facing matters for what the character can reach. Inferred.

## Walls, drops and openings

### The game's ray

Read in the code.

| Function | MK11.exe | MK11_DX12.exe |
|---|---|---|
| Ray (start, end, hit result or null, all layers) returns 1 on a hit | 518340 | 51A970 |
| Simple ray (start, end, flags) returns true on a hit | 99CC20 | 99FC30 |
| Floor below (out position, position), looks 10000 units down | 98C1B0 | 98F1C0 |
| Pointer to the shared ray query; null means no ray possible | 31EDEC0 | 3218F60 |

Start and end are pointers to 3 floats in world units.

Simple ray:

- It needs no structures of our own. With flags 0 it uses the filter FFDF, the one the Krypt uses for floors. It only says hit or no hit.

Ray with hit result:

- The query has a 16-bit filter at +10. Save it, set FFDF, call, restore it.
- The result buffer needs 3F0 bytes. The ray function reads one number at +3E4 and writes only plain values, so a buffer filled with zeros is enough. Nothing has to be freed.
- Result +58: hit point, 3 floats. Result +88: surface normal, 3 floats. Result +3E8: the physics body that was hit.
- Pass 0 as the fourth value.

Floor below:

- The returned height is not the floor itself. It is the floor minus 1, plus half the capsule height, plus the capsule radius: the centre of the player's capsule.
- When nothing is below, it returns the starting height unchanged. It cannot tell "no floor" apart from a floor at that height. The ray with a result is better for drops.

| Value | MK11.exe | MK11_DX12.exe |
|---|---|---|
| Capsule radius, float, filled from the script | 34B06CC | 34E030C |
| Capsule height, float, filled from the script | 34B06D0 | 34E0310 |

### Is it safe to call

- The player's own update reaches this same ray when it returns the player to the checkpoint. The game also casts rays every frame while falling and climbing. Read in the code.
- So calling it from inside that update, on that thread, follows the game's own use. Inferred, not tested.
- Do not call it from another thread. The query object is shared, and no lock was seen in the ray wrapper.
- Check the manager, the ready byte and the query pointer first. The query is destroyed when the Krypt ends.
- Keep the number of rays per frame small. The cost was not measured.

### Suggested use (proposal, untested)

- Wall: a ray at knee height and one at chest height in the wished direction. The distance is from the start to the hit point.
- Drop: a ray straight down from a point one step ahead, starting at chest height. No hit, or a hit far below the feet, is a drop.
- Opening: a ring of rays around the player. A gap between two near hits is an opening.
- Limit: a ray has no thickness. A gap may be too narrow for the player. A shape sweep exists in the physics code (15D6800 and 15B6460), but it needs a physics shape and no simple game function for it was found.

## Navigation data

- No navigation mesh, path node, waypoint or pathfinder class or text was found in the program. Not found does not prove that none exists in the map data.
- BGND_Krypt_NavBO is not navigation data. It is a script for a test level. "Krypt.Nav" in the files is the name of an animation set for walking and running.
- The "Navigating" state in the code is the walking animation, not route finding. Read in the code.
- The island script names zones and connectors, for example GLSpiderZone1 to GLSpiderZone11, GLSpiderConnector12 and GLConnectorEL12. The names look like pairs of joined areas in Goro's Lair, used by the spiders and by a travelling monster. Inferred from names only. This could become a small area graph. Positions and shapes belong to the map data research.

## Where to hook

| Candidate | MK11.exe | MK11_DX12.exe | When it runs |
|---|---|---|---|
| Player update, class table entry +B0 | 9BF520 | 9C2530 | for the Krypt player object only |
| General frame step | 99BA30 | 99EA40 | in every mode; checks the manager itself |

- Recommended: the player update. The first argument is the player object. Run the original first, then read. It returns early while the ready byte is 0.
- Whether either runs during pause, menus and cutscenes is not established.
- Read leaving the Krypt from the globals, not from a hook: the player update simply stops.

Byte patterns. Two question marks mean any byte. Each matches exactly one place in each program, at the start of the function.

Player update:

`48 8B C4 55 56 41 57 48 8D 68 D8 48 81 EC 10 01 00 00`

General frame step:

`40 57 48 83 EC 40 48 C7 44 24 20 FE FF FF FF 48 89 5C 24 58 48 89 6C 24 60 48 89 74 24 68 48 8B 1D ?? ?? ?? ??`

Death report (optional, observe only):

`48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 83 B9 A0 0B 00 00 00`

Functions to call, not hook. Ray:

`48 8B C4 41 56 48 81 EC 90 00 00 00 48 C7 40 98 FE FF FF FF 48 89 58 08 48 89 68 10 48 89 70 18 48 89 78 20 49 8B F8`

Simple ray:

`48 8B C4 57 48 81 EC 20 04 00 00 48 C7 44 24 20 FE FF FF FF`

Facing:

`40 53 48 83 EC 70 48 8B 01 4C 8D 44 24 30 48 8B DA 48 8B 15 ?? ?? ?? ?? FF 90 48 02 00 00 48 8D 54 24 20 48 8D 4C 24 30 E8 ?? ?? ?? ?? F2 0F 10 00 8B 40 08`

## What one live log would settle

Log from the player update, four times a second: frame number, thread number, position, actor yaw, facing yaw, camera yaw, stick, run button, activity number, state name, input allowed, falling frame. Then walk this route:

1. Stand still, walk, hold run. Settles the run button and the real speeds.
2. Turn the character on the spot and while walking. Settles whether the actor yaw follows the facing.
3. Walk into a wall. Settles whether the position stops changing.
4. Climb something, use a ladder, jump off. Settles the climbing states.
5. Open the pause menu, the map and the inventory. Settles whether the update keeps running.
6. Fall or get hurt by a trap, and watch a cutscene. Settles death and cutscene signs.

In a second log, add six rays: floor, and walls ahead, left, right and behind at chest height, plus the floor one step ahead. Log hit point, normal and the time taken. This settles:

- whether the filter FFDF ignores the player's own body and trigger areas;
- whether doors, breakable walls and railings count as hits;
- the cost per ray;
- that the unit is one centimetre, by comparing the capsule height and floor distances.
