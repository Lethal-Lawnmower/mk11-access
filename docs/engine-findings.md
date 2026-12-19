# Engine findings

Read from the files on 2026-12-19 (static analysis). The hook places have since worked in the running game, the rest is marked where it was seen.
Addresses are offsets from the image base 0x140000000.

## Programs

| | MK11.exe (DirectX 11) | MK11_DX12.exe |
|---|---|---|
| Size | 57,773,568 | 57,973,248 |
| Link time | 2025-11-13 04:16:45 | 2025-11-13 04:20:01 |
| SizeOfImage | 0x3E26000 | 0x3E86000 |

Both import `DINPUT8.dll` and `XINPUT9_1_0.dll`. Steam asks which one to start. Class names (RTTI) are readable.

## Screen functions, MK11.exe

| Offset | Meaning |
|---|---|
| 0xECDE50 | UIElement constructor (this, parent, name) |
| 0xEE6790 / 0xEE6850 | GotoAndPlay by label / by frame |
| 0xEE6900 / 0xEE69C0 | GotoAndStop by label / by frame |
| 0xEE6A70 | Invoke (element, name) |
| 0xEE7300 | Invoke with arguments (element, name, format, va_list); 0xEE6C40 is its variadic form |
| 0xEE6C60 | Invoke with arguments taken from a game script |
| 0xEE7DB0 / 0xEE7FD0 / 0xEE90F0 | SetText plain / HTML / with an html flag |
| 0xEE1020 | Text set on a Scaleform value; calls 0xBCF0E0, probably the button-token replacement |
| 0xEE85B0 | SetVisible (element, on) |
| 0xDA4750 | Opens a movie (engine, name, ...), returns the FGFxMovie; one caller, 0xEE2D30 |
| 0xDAF690 | The load job behind it |
| 0xDA1780 | FGFxMovie destructor |
| 0xECE230 / 0xED0940 | UIScreen constructor / deleting destructor; 0xED9330 creates screens |

Scaleform itself: 0x223C110 SetText (interface, data, wide, html), 0x2216CA0 goto label (…, label, stop),
0x2216BD0 goto frame, 0x2218BA0 invoke, 0x22380A0 set display info, 0x2094060 get variable by path.
A few screens bypass UIElement and use these with a fixed path: loading text, chapter titles, rewards, subtitles
(0xEC6630, `_root.textPos.subtitle`).

## Objects

- UIElement: +0x78 path ("_root.a.b"), +0x80 length with the zero, +0x88 Scaleform value (+0x10 interface, +0x18 type,
  +0x20 data), +0x90 queued flag, +0x98 parent, vtable +8 gives the UIScreen.
- UIScreen: +0x18 GFx movie, +0x20 FGFxMovie, +0x28 root element, +0x58 elements.
- FGFxMovie (0x150 bytes): +0x08 name, +0x10 length, +0x40 definition, +0x48 GFx movie.

The vtables of the queued Scaleform work classes lead to the same functions in MK11_DX12.exe (`tools/binary.py classes Scaleform`).

## Packages (.xxx)

Magic 0x9E2A83C1, version 0x9D0301, "MK11". From 0x28: names, exports, imports, each u32 count and u64 offset.
At 0x68 the number of sections; each has u32 name length, name, four u64 (image offset, image size, file offset, packed
size), u32 chunk count, then the same four u64 per chunk. Chunks are Oodle blocks as in Injustice 2
(`oo2core_5_win64.dll`). Exports have 76 bytes, imports 20. `tools/unpack.cpp` and `tools/packages.py` read them:
156 of 156 UI packages unpack and give 113 movies (Scaleform version 14 to 17).
That count missed `UIGEARSCREEN_ScriptAssets.xxx` (11 movies, `ui_s_Gear*`), whose name does not begin with `ui_`. Found in the first log, 2026-12-19.
All movie names in the program were then compared with the unpacked ones: only picture packs and the fighters' own victory and fatality art are left out.

## Protections in the program

The game guards some numbers, such as currencies, and looks for cheating tools. The mod does not touch, disable or work around any of this: it hooks no function marked for protection,
reads no guarded number and changes no game file. Currencies come from the texts on the screen. How the online servers treat a modified game is not known.

## Addresses in both programs

Found with `tools/match.py` (same code in both) and, for data, by comparing the operands of matched functions. Every row matched exactly one place.

| What | MK11.exe | MK11_DX12.exe |
|---|---|---|
| UIElement constructor | ECDE50 | ED0610 |
| GotoAndPlay label / frame | EE6790 / EE6850 | EE8CD0 / EE8D90 |
| GotoAndStop label / frame | EE6900 / EE69C0 | EE8E40 / EE8F00 |
| Invoke / with arguments / from a script | EE6A70 / EE7300 / EE6C60 | EE8FB0 / EE9840 / EE91A0 |
| SetText / SetHtmlText / SetText with html flag | EE7DB0 / EE7FD0 / EE90F0 | EEA2F0 / EEA510 / EEB630 |
| SetVisible | EE85B0 | EEAAF0 |
| SetImage (element, picture name) | EE8120 | EEA660 |
| Open movie / FGFxMovie destructor | DA4750 / DA1780 | DA7970 / DA49A0 |
| UIScreen constructor / deleting destructor | ECE230 / ED0940 | ED09F0 / ED3100 |
| Replace button tokens (self, std::wstring*) | BCF0E0 | BD21B0 |
| Subtitle / loading text / chapter title, set directly | EC6630 / B54410 / B65A50 | EC8D90 / B572D0 / B68910 |
| Contact | 499A50 | 49BF70 |
| Apply health change / SetHealth | 47EA20 / 4CCC00 | 480F40 / 4CF120 |
| Text entry; its `je` to the game's own box; state | 5CAB50; 5CACB3; 339ED90 | 5CD6D0; 5CD833; 33CE840 |
| Window procedure | 1539B80 | 1518690 |
| Button code of an XInput pad / of a DirectInput pad | D9BFC0 / 370320 | D9F1E0 / 372CB0 |
| XInputGetState jump (no longer used) | 23A1A71 | 23C5991 |
| Pointer to the game object | 34B4E20 | 34E4CC0 |
| Object serials (0x1770 entries) | 363E4B8 | 3675FA8 |
| Controller slots | 3568100 | 3598070 |
| Arena left end / axis / left and right limit | 31EB988 / 31EB9B0 / 31EB9D0, 31EB9D4 | 3216988 / 32169B0 / 32169D0, 32169D4 |

## Fighters (static reading)

- Game object: +8 flags (4: the round runs; Contact checks it), +0x798 round state, -1 at first; its other values are not understood.
  No counterpart of Injustice 2's GS_PLAY was found, so the mod asks for two valid fighters instead.
- Team i at game+0x768+8i: +0 index of the active member, +8 array of player infos, +0x10 count.
- Player info: +0x20 fighter, +0x28 index and +0x2C serial of it, +0x30 controller slot, +0x150 team, +0x3D8 a meter 0 to 1 (offensive or defensive: not known).
- Fighter: +0x20 actor, +0x950 player info, +0xC20 health, +0xC24 full health. Actor: +0x118 position.
- Controller slots: 12 of 0xF10 bytes, +0 number (0 to 7 real), +0x10 linked slot, +0x18 flags (0x400 off).
- Contact (victim, scale, damage, extra, attacker, blocked 1 or 2, move, kind, int, int, hit, int, byte). Kinds: 0, 1 high; 2, 7, 8 mid; 3, 5, 6 low;
  4 overhead; 9 to 14 unblockable; 15 to 24 throw; 25 and more no attack.

## Controllers (static reading, 2026-12-19; addresses of `MK11.exe`)

`qloc::DeviceInputDaemon` (366F50) asks all pads every 10 ms. Two classes, `XInputDoohickey` and `DirectInputDevice`, have the same base; virtual function +0x148 returns the buttons as the game's own code.
The base (D9CC00) calls it, then applies the player's bindings. Without Steam Input a PlayStation controller is a DirectInput pad; XInput never sees it.

- Code, with the names from the game's table (36A250): 1 Up, 2 Down, 4 Left, 8 Right (cross or left stick), 10 X, 20 Y, 40 A, 80 B, 100 Select, 200 Start, 2000 LStick, 20000 RStick.
  400 and 4000 are the shoulders, 800 and 8000 the triggers (from the XInput bits).
- Object: +0x10 state (2: gone), +0x1A four int16 for the sticks (up is positive for both kinds), +0x11C last code, +0x14 code after the bindings.
- DirectInput only: +0x1B8 the raw state, its button bytes at +0x1E8. Default layout (36ED20): button 8 Select, 9 Start, 11 RStick. Button 10, the left stick click, is missing there.
- A DirectInput pad is only read further when something changed, so the mod repeats held buttons itself.

Pause menu: `ui_s_ListMenu` plays `screenFade` "BuildOn" when it opens over a fight and "Off" when it closes (log, 4 times each).

## Text entry (static reading)

As in Injustice 2: in Big Picture the game asks Steam for its keyboard, otherwise it opens its own box. Changing `0F 84` to `90 E9` at the address above always
takes the own box. State 1: Steam's keyboard is open, 4: refused. The title is in the fourth argument.

## Movies (static reading, 2026-12-19)

- The four lists in `src/*.inc` come from `tools/hidden_clips.py`: about 600 clips that rest without their texts, about 150 and the player levels that open by themselves, about 170 parts missing at the start,
  about 2350 parts that disappear with a certain label. The last list is new: MK11 hides single parts by label much more often (`gone_on_label`).
- Shared parts (`ui_k_*.swf`) are placed by class name. `tools/label_check.py` follows them since 2026-12-19; before that the lists knew nothing about their insides.
- A part that is gone when a label comes to rest can still be readable for half a second or more on the way (rank up). Such parts are not listed.
- A movie's first clip can itself rest hidden. The list then says `_root`; a label on the empty path opens it.
- Leaderboard: heading `Column_(i+1)` belongs to `RowText_i`, `Column_6` to `WideRowText_0`, `Column_0` is the name.
- Results: `Header_1` and `Header_2` stand over `Grid_0_row` and `Grid_1_row`, `Header_0` is the title, `Footer_1` and `Footer_2` the totals.
- From the first log (2026-12-19): `ui_s_Gear*` and `ui_s_KombatKardModule` fill their pages and set the focus in them while these are closed; the page opens later with "BuildOn" and the focus label is not played again.
  The Kombat Kard also sets the scroll bars of its closed pages.
- The variations in `ui_s_GearLoadout` are a ring of cards; the name is in `lodaoutPanel.loadoutName` (spelled so), not on the card.
- The inventory's items are pictures with a count. Name and description are in `InventoryPreview` and are written right after the focus label.
- The main menu's cards are in `ui_s_MainMenuWorld`, their header and descriptions in `ui_s_MainMenuModules`.
- Button pictures (`ui_s_legal`, MainTimeline): `[FP] [BP] [FK] [BK]` are drawn with `PS4_RLeft PS4_RUp PS4_Accept PS4_Back`, so Square, Triangle, Cross, Circle; `[X360_FP]` and so on are the Xbox ones, `[A] [B] [X] [Y]` general ones that the game replaces.
- Controller page: the buttons are in `LineItem_10.FocusElement.InputGrid` (`LineItem_9` in the older `ui_s_ControllerConfig`). MK11.exe 0x930E20 begins editing: label `Hold` on `Tooltip` in the main menu's version, and
  the text `QLOC_EditActive` in that row's `PrimaryText`; 0x930F70 ends it. 0x934C30 writes the buttons; without one the text is `![`.
- The move height is a label of `moveTypeImage`, not a text.

## Hook places (checked 2026-12-19)

`tests/site_test.cpp` compares the bytes of all 23 places with both programs and lets MinHook prepare each: 0 failed. The programs were not run.

## Texts that go past UIElement (parity pass, 2026-12-19)

All callers of 0x223C110 (SetText) in MK11.exe were listed. Story screens use it directly, in `ui_s_ChapterTitles`:

| What | MK11.exe | MK11_DX12.exe | Arguments |
|---|---|---|---|
| Title card | B66B50 | B69A10 | movie, text, kind: 0 Center, 2 Left, 3 Right, 0x15 FullScreen, 0x16 ForcedSubtitle. Also moves `TitleCardPos` itself |
| Show "please wait" | B68BB0 | B6BA70 | none; does nothing while its flag (34B779C / 34E7630) is set. The text is written earlier by the loading text function |
| Reward heading, not hooked | B54670 | B57530 | object with movie at +8, text at +10; always "Story / Rewards" |

The store's `setText` is called with `%ls,%ls` and the same text twice (caller 0xD55418).

## Greyed-out fighters

0x358920 (MK11.exe) fills the fighter grid (`cells.Cell_#.Cell.cellImage`) through 0x3579C0 and SetImage, with a picture named `#MainlineManaged.UI.ui_ps_CharacterImages.cell_<fighter>.tga` (seen in the log); before the ending stands:

- plain when one of the players may choose the fighter (0xAAB620),
- `_lock` when none may,
- `_cs` for the cell called `alwaysLocked` and when 0x57EFD0 is set: read as "coming soon" from the neighbouring texts, not proven, so the mod says "not available".

The movies have no label or text for it. 0x35F3F0 writes the buy or download text (`AcceptToBuyDLCChar`, `AcceptToDownloadDLCChar`, section `PlayerSelect`) for the fighter under the cursor when 0x575510 says it is not owned.

## Kombat Kard lists

The scroll bar's arguments are start and end of the visible part in percent: 7 of 37 fighters gives "0 , 18.9189", 6 of 10 replays "0 , 60". Only the start 0 has been seen; the position of scrolled rows follows from it.
0xA7E450 fills the Kombat League history, 0xA7ED50 the replays, 0xA7F950 the medallions.

## All movies, and the wallets (2026-12-19)

- A scan of every package in `Asset` found 136 movies. All are known to the mod except four developer tests and the fighters' own art. Not readable: `aut_fi`, `ben_fi`, `Tweakvars`.
- Clips that a movie's own script opens, without a call from the program, were compared with `own_clips.inc`: only `ui_o_Theater totalRespect.unlockItem` is not in it, and it has nothing but `SnapOff`.
- Shop price: the script in frame 1 of `RemovePrice_46` (`ui_s_KombatFeedModal`) does `this.CurrencyIcon.gotoAndPlay("Premium")`, and the program never touches that picture. The price is always in Time Krystals.
  `DiscountText` exists only on the label "Discount".
- Injustice 2 Access asks the game for the balance. In MK11 those numbers are guarded, so they are not read. The game writes the amounts as text in: the Kard preview in the menus (also while closed), the Kard, the shop,
  the end of a match (`Player_0` is not always the own side) and the move list ("[skipFight] 0 [easyFat] 0").
  An amount can therefore be old; "Last seen" says so.
