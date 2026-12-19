# Screens

From the movies' own structure and the program's UI calls, 2026-12-19. Not seen in the running game. The table the mod uses is `src/screens.cpp`.

## The rule

A clip with the cursor plays `GainFocus` or a variant; `LoseFocus` takes it away. The texts inside that clip, or inside the numbered clip around it, are the item.
`LinesN`, `CellsN` and `QuestsN` give the number of places in use. `Off`, `Hide` and `BuildOff...` hide a clip and what is in it.
A text that is not shown is not spoken; the four lists in `src/*.inc` say what a label shows or hides.

## Exceptions

| Movie | What is different |
|---|---|
| `ui_ps_CharGrid` | cells are pictures; the name is in `P1module`/`P2module.charNameState.nameText` |
| `ui_ps_CharGrid`, `ui_ps_CharSelectGrid` | a greyed-out fighter is only a picture called `_lock` (`src/kard.cpp`) |
| `ui_s_KombatKardModule` | replays name their fighters only by picture; the order of every page is set in `src/kard.cpp` |
| `ui_ps_ArenaSelect` | cells are pictures; the name is in `grid.p1ArenaName` |
| `ui_o_Leaderboards` | values stand apart from their headings and are paired by number |
| `ui_i_EndOfMatch` | a table, read row by row |
| `ui_i_movelist` | kind of moves, heading, move, buttons, place in the whole list; then height, figures, properties, damage type |
| `ui_i_Tutorial`, `ui_i_TutorialWindows` | instruction, tasks; steps of a combo and how each went |
| `ui_s_LegalDocumentViewer` | long text, read in parts |
| `ui_s_QlocControllerConfig` | presets with their buttons, the grid while editing, see `controls.cpp` |

## Never spoken or logged

Chat, typed text and speech-to-text are neither spoken nor logged. Account names are spoken but not logged (`is_typed`, `is_account_name`).
