# Plan: the GUI editor (sqgui and sqIDE's GUI editor screen)

Status: **vision confirmed 2026-12-20.** Jesse answered the eight
questions at the end on 2026-12-18: the editor is for him but built
polished, landscape only. On 2026-12-20 he confirmed the vision, with its
extension options brought in line with squared's extension plan: "do that
changes to match the rest and its good."
Process: squared `docs/guidelines/planning.md`.

Research: [../research/gui-editor.md](../research/gui-editor.md).

The editor is two parts: sqgui (the layout format, its compiler, its checks
and its edit commands) and the GUI editor screen in sqIDE. This plan covers
both; sqIDE's plans index points here.

## Vision (confirmed 2026-12-20)

Jesse's words this draws on:

- 2026-12-17: "The gui editor is under conceptualized, which is my bad
  becuase i have no real experience using one." Research "games engines
  like Godot, or Java's netbeans, and visual basic for applications. They
  are not exactly like squared's sqgui but the use cases are similar."
- 2026-12-16: the GUI editor's pointer was "jumpy", with no tap or
  double-tap right click; buttons were unequal and shifted with zoom.
- 2026-12-14: "I am looking for minimal clutter." 2026-12-15: "no splits.
  Everything gets its own tab."

Vision, as confirmed:

> The GUI editor lets a person build a squared screen on the phone without
> guessing. It shows how the screen is built, rows of cells, so the person
> always knows where a widget will go and why it has its size. Every change
> is a named command with a big target, so a scroll or a tap never moves
> anything by accident, and every change shows at once and can be undone.
> The preview shows the screen at each size and look the app will meet. A
> button is wired to the app the way Visual Basic's double-click did it:
> pick or make the action, then jump to the model's code. The editor writes
> the same JSON a programmer writes in Code, and nothing it makes is a file
> people are told not to touch.

## End goal

### Must

1. **In-process editing**: sqIDE links sqgui's edit module and checks,
   holds the file in memory, compiles only the changed layout. An edit
   shows within one frame on the phone. The `sqgui` program stays for
   scripts, on the same module.
2. **Undo and redo**, merged (a drag is one step), labelled; kept in memory
   while sqIDE runs, or saved across restarts, as a setting (Jesse,
   2026-12-18).
3. **Structure you can see**: an outline of rows and cells, a Blueprint
   toggle on the preview; a row, a column and a cell can each be selected;
   empty cells, spans and hidden cells shown.
4. **The placement rule on screen**: one line in Properties saying what
   places the widget; grow and fill in words (Hug, Fill, Grow per axis).
5. **Named structural commands**: insert before or after, new row above or
   below, move, wrap in table, flow or scroll, unwrap, duplicate, delete;
   each a button and a key, each one undo step.
6. **No accidental edits**: pan, zoom and scroll never change the file; a
   move starts only from a Move command or by holding the selected widget
   and dragging it to a drawn target (Jesse, 2026-12-18); the selection's
   handles win hit tests with 48-unit zones.
7. **Back goes up a level**: cell, row, table, then out.
8. **Events**: on a button's Tap, choose navigation, an existing address,
   or **New address**, which also writes an empty C++ handler in the model
   and opens it in Code (Jesse, 2026-12-18).
9. **Checks as you edit** (exists): an edit the build would stop for is not
   saved, and the reason is shown.
10. **Landscape** (Jesse, 2026-12-18: "just landscape. like sprite
    studio."): the editor is laid out for a phone held sideways.
11. **Layers with alignment**: a widget can sit over another (a HUD panel
    over the game map), pinned to an edge or corner, and moves with the
    screen size. sqgame's HUD sketch (sqgame `docs/research/hud-sketch/`)
    is the first user, and its panels, keys and bindings are data the
    editor edits.
12. **Sample data** for bound addresses, kept beside the layout and never
    shipped, so bars and numbers show while designing; later, live data
    from a running game's systems (Jesse, 2026-12-18).

### Should

- Multi-select (long press starts a selection mode with check boxes).
- Copy, cut and paste nodes as JSON text.
- More preview checks: font scale, light and dark, Motif looks.
- Code and the GUI editor share selection by path; saving JSON in Code
  updates the preview.
- Properties: declared keys first, then "Add a key".
- A tab-order view.
- Live mode against sample data, then against a running game.
- The pointer pad as a setting, off by default, for fine work (Jesse,
  2026-12-18).

### Could

- Make a component from a selection.
- A connections view: each tap drawn as an arrow to its screen.
- Read-only preview of screens built in C++.

### Extension options

Through squared's standard extension facilities (squared
`docs/plans/extensions.md`, confirmed 2026-12-20). Most hooks are data a
plugin cartridge carries. A hook that needs speed, such as a canvas tool
that paints tiles, can be a compiled library: a library signed by a key the
user accepted runs inside the editor's process through `sq.plugin`, whose
one C entry squared hides, so its author writes plain C++. Safe start is
the net: if the editor crashes while a library is loaded, the next start
offers to turn it off. Hooks work the same in every squared app, and
nothing assumes clang or other build tools on the device; libraries arrive
prebuilt through pkg or an archived `.sq`.

| Hook | Use |
|---|---|
| Palette group | sqgame adds "Game": a tile view, a HUD bar |
| Key editor for a property type | a tile picker for a `tile` key |
| Canvas tool | paint tiles on a tile view in the preview |
| Command | "Insert HUD", "Preview with game data" |

## Sprints

Sprints 1 to 4 were built on 2026-12-29 and 30, in this order; 5 to 7 are
next. What a small app built by touch showed first, each choice taken on the
way, and the same app built again after:
[gui-editor-decisions.md](gui-editor-decisions.md).

### Sprint 1: Edits in one frame (done in code, not yet measured on a phone)

Link `sqgui/src/edit.cppm` and the checks into sqIDE. Hold the open file's
text in memory, apply an edit as a splice, compile the one layout, update
the preview; write with sqgui's write-and-rename. Stop starting `sqgui`
with `popen` per edit and rereading every layout and descriptor
(sqIDE `sq_app/src/ide/editor.cpp:481-582`, `1023-1028`, `3300-3345`).

- Repos: sqgui (make the module linkable), sqIDE.
- Done when: an edit shows in the first frame after the command, measured
  on the phone; memory before and after recorded.

### Sprint 2: Undo and redo in memory (done)

Per file, merged and grouped, labelled, capped by bytes. sqgui's 50
whole-file disk copies (`sqgui/src/main.cpp:420-505`) stay for the CLI only.

- Repos: sqgui (an undo module both faces can use), sqIDE.
- Undo lasts while sqIDE runs, or across restarts by setting (question 8).

### Sprint 3: Structure you can see (done)

The outline of rows and cells as the editor's backbone; the Blueprint
toggle; row, column and cell selection; the placement line in Properties.

- Repos: sqIDE; squared if the outline is a list widget others need.
- For Jesse, built polished: outline and canvas both, with the placement
  rule shown on screen (question 1).

### Sprint 4: Commands that never surprise (done, not yet tried on a phone)

The structural commands as buttons and keys; Move only from a command or
a held handle; bigger handle zones; tap, double tap and right-click (long
press) working the same on the preview and the outline; Back up a level.
This replaces the jumpy pointer behaviour reported on 2026-12-16.

- Repos: sqgui (commands), sqIDE, squared (shared slop, long-press and
  double-tap numbers; developer guidelines 7.4).
- Hold and drag on the preview (question 2); the pointer pad becomes a
  setting, off by default (question 3).

### Sprint 5: Wire a button to the model

New address (adds to `names.json` with its verb and type), then Open in
model, with an empty C++ handler written for it (question 4).

- Repos: sqgui, sqIDE.

### Sprint 6: Text and preview together

Shared selection by path between Code and the editor; the preview reloads
when the JSON is saved in Code; copy and paste as JSON.

- Repos: sqIDE.

### Sprint 7: Plugin hooks

The four hooks above, built on the extension plan's data layer, and on
its library layer for canvas tools.

- Repos: sqgui, sqIDE, squared.
- Waits on: squared's extension plan sprints 1 to 3 (declarations, tool
  protocol, the library boundary), and sqgame's need.

## Tasks

- Write the GUI editor screen's component contract (squared
  `docs/guidelines/developer.md`, 7.5).
- Add font scale and the Motif looks to the Sizes preview.
- Add the sample-data file beside each layout (question 6).
- Look at SpriteStudio's landscape editor layout as the reference for the
  landscape editor (question 7). Done: decision D1.
- Record edit latency and memory in this plan after Sprints 1 and 2. On the
  build machine: 0.2 ms an edit of a layout of 120 widgets, no process
  started; a hundred undo steps hold a few kilobytes, 256 at most. On the
  phone: to be measured.

## Questions for Jesse

1. **Who is the GUI editor mainly for?** You, who could also write the
   JSON, or someone new to squared who never opens it? The first needs a
   lean outline plus Code; the second needs both outline and canvas
   polished, and the placement rule taught on screen.
   Answered 2026-12-18: "Its for me but like 2".
2. **Should a finger ever move a widget on the preview?** Either the
   preview only selects and moves are buttons, or you hold the selected
   widget and drag it to a drawn target.
   Answered 2026-12-18: hold and drag.
3. **Keep the pointer pad?** It is precise, but takes a strip of screen and
   is a second way to select.
   Answered 2026-12-18: keep it as a setting.
4. **A new action on a button:** should the editor only add the address and
   open the model, or also write an empty handler in C++?
   Answered 2026-12-18: write the empty handler.
5. **Do sqgame's screens need widgets at exact spots** (a health bar pinned
   over the map), or is a stack with alignment enough?
   Answered 2026-12-18 with a sketch of sqgame's HUD and: "i want it to
   be almost fully programmable." Read as layers with alignment.
6. **Made-up values in the preview** for bound addresses? That means a
   sample file per layout.
   Answered 2026-12-18: "sample date, eventually data from systems."
7. **Portrait only on the phone at first?**
   Answered 2026-12-18: "just landscape. like sprite studio."
8. **Should undo survive closing the editor or restarting sqIDE?**
   Answered 2026-12-18: "Allow either as an option."
