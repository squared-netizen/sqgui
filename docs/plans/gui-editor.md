# Plan: the GUI editor (sqgui and sqIDE's GUI editor screen)

Status: **draft, 2026-12-17.** The vision below is drafted from Jesse's
words and waits for him to confirm or correct it. Nothing in this plan is
built until it does. Process: squared `docs/guidelines/planning.md`.

Research: [../research/gui-editor.md](../research/gui-editor.md).

The editor is two parts: sqgui (the layout format, its compiler, its checks
and its edit commands) and the GUI editor screen in sqIDE. This plan covers
both; sqIDE's plans index points here.

## Vision (draft, for Jesse to confirm)

Jesse's words this draws on:

- 2026-12-17: "The gui editor is under conceptualized, which is my bad
  becuase i have no real experience using one." Research "games engines
  like Godot, or Java's netbeans, and visual basic for applications. They
  are not exactly like squared's sqgui but the use cases are similar."
- 2026-12-16: the GUI editor's pointer was "jumpy", with no tap or
  double-tap right click; buttons were unequal and shifted with zoom.
- 2026-12-14: "I am looking for minimal clutter." 2026-12-15: "no splits.
  Everything gets its own tab."

Drafted vision:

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
2. **Undo and redo in memory**, merged (a drag is one step), labelled.
3. **Structure you can see**: an outline of rows and cells, a Blueprint
   toggle on the preview; a row, a column and a cell can each be selected;
   empty cells, spans and hidden cells shown.
4. **The placement rule on screen**: one line in Properties saying what
   places the widget; grow and fill in words (Hug, Fill, Grow per axis).
5. **Named structural commands**: insert before or after, new row above or
   below, move, wrap in table, flow or scroll, unwrap, duplicate, delete;
   each a button and a key, each one undo step.
6. **No accidental edits**: pan, zoom and scroll never change the file; a
   move starts only from a Move command or a held handle; the selection's
   handles win hit tests with 48-unit zones.
7. **Back goes up a level**: cell, row, table, then out.
8. **Events**: on a button's Tap, choose navigation, an existing address,
   or **New address**, then **Open in model** in Code.
9. **Checks as you edit** (exists): an edit the build would stop for is not
   saved, and the reason is shown.

### Should

- Multi-select (long press starts a selection mode with check boxes).
- Copy, cut and paste nodes as JSON text.
- Sample data for bound addresses, kept beside the layout, never shipped.
- More preview checks: font scale, light and dark, Motif looks.
- Code and the GUI editor share selection by path; saving JSON in Code
  updates the preview.
- Properties: declared keys first, then "Add a key".
- A tab-order view.
- Live mode against sample data.

### Could

- Make a component from a selection.
- A connections view: each tap drawn as an arrow to its screen.
- Read-only preview of screens built in C++.
- Landscape editing.

### Extension options

Through squared's standard extension facilities (squared
`docs/plans/extensions.md`), as data a plugin cartridge carries; the editor
never runs plugin C++ in its own process:

| Hook | Use |
|---|---|
| Palette group | sqgame adds "Game": a tile view, a HUD bar |
| Key editor for a property type | a tile picker for a `tile` key |
| Canvas tool | paint tiles on a tile view in the preview |
| Command | "Insert HUD", "Preview with game data" |

## Sprints

### Sprint 1: Edits in one frame

Link `sqgui/src/edit.cppm` and the checks into sqIDE. Hold the open file's
text in memory, apply an edit as a splice, compile the one layout, update
the preview; write with sqgui's write-and-rename. Stop starting `sqgui`
with `popen` per edit and rereading every layout and descriptor
(sqIDE `sq_app/src/ide/editor.cpp:481-582`, `1023-1028`, `3300-3345`).

- Repos: sqgui (make the module linkable), sqIDE.
- Done when: an edit shows in the first frame after the command, measured
  on the phone; memory before and after recorded.

### Sprint 2: Undo and redo in memory

Per file, merged and grouped, labelled, capped by bytes. sqgui's 50
whole-file disk copies (`sqgui/src/main.cpp:420-505`) stay for the CLI only.

- Repos: sqgui (an undo module both faces can use), sqIDE.
- Waits on: question 8.

### Sprint 3: Structure you can see

The outline of rows and cells as the editor's backbone; the Blueprint
toggle; row, column and cell selection; the placement line in Properties.

- Repos: sqIDE; squared if the outline is a list widget others need.
- Waits on: question 1.

### Sprint 4: Commands that never surprise

The structural commands as buttons and keys; Move only from a command or
a held handle; bigger handle zones; tap, double tap and right-click (long
press) working the same on the preview and the outline; Back up a level.
This replaces the jumpy pointer behaviour reported on 2026-12-16.

- Repos: sqgui (commands), sqIDE, squared (shared slop, long-press and
  double-tap numbers; developer guidelines 7.4).
- Waits on: questions 2 and 3.

### Sprint 5: Wire a button to the model

New address (adds to `names.json` with its verb and type), then Open in
model. Whether the editor writes an empty handler waits on question 4.

- Repos: sqgui, sqIDE.

### Sprint 6: Text and preview together

Shared selection by path between Code and the editor; the preview reloads
when the JSON is saved in Code; copy and paste as JSON.

- Repos: sqIDE.

### Sprint 7: Plugin hooks

The four hooks above, built on the extension plan's data layer.

- Repos: sqgui, sqIDE, squared.
- Waits on: squared's extension plan sprints 1 and 2, and sqgame's need.

## Tasks

- Write the GUI editor screen's component contract (squared
  `docs/guidelines/developer.md`, 7.5).
- Add font scale and the Motif looks to the Sizes preview.
- Add the sample-data file, if question 6 is yes.
- Record edit latency and memory in this plan after Sprints 1 and 2.

## Questions for Jesse

1. **Who is the GUI editor mainly for?** You, who could also write the
   JSON, or someone new to squared who never opens it? The first needs a
   lean outline plus Code; the second needs both outline and canvas
   polished, and the placement rule taught on screen.
2. **Should a finger ever move a widget on the preview?** Either the
   preview only selects and moves are buttons, or you hold the selected
   widget and drag it to a drawn target.
3. **Keep the pointer pad?** It is precise, but takes a strip of screen and
   is a second way to select.
4. **A new action on a button:** should the editor only add the address and
   open the model, or also write an empty handler in C++?
5. **Do sqgame's screens need widgets at exact spots** (a health bar pinned
   over the map), or is a stack with alignment enough?
6. **Made-up values in the preview** for bound addresses? That means a
   sample file per layout.
7. **Portrait only on the phone at first?**
8. **Should undo survive closing the editor or restarting sqIDE?**
