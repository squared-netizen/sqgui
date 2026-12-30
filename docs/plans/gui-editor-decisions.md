# The GUI editor: decisions taken while building it

Log for [gui-editor.md](gui-editor.md). Jesse, 2026-12-28, on the frame
memory work: "instead of questions this time answer them yourself and put a
log of it in the docs." On 2026-12-29 he said of the editor: "It still kind
of sucks. It would be clunky and difficult to really work with it for even a
small application." Each choice below follows his words where he gave them,
then the priorities (RAM, speed, ergonomics, extensibility). He can overrule
any of them.

## What a small app showed (2026-12-29)

Before any change, a dice roller's screen was built in the editor by touch
alone: six rows, eleven widgets, five addresses. sqIDE `51f6a3b` ran on a
Linux host through the backend a phone draws with (GLES, off screen), at
2340 x 1080 and 420 dpi, a phone held sideways. Not on a phone.

After about 25 touches two of the six rows were done, and three widgets had
landed in the wrong place. What got in the way, worst first:

| # | What happened | Where it is dealt with |
|---|---|---|
| 1 | The screen being edited is 93 x 196 on a 1170 x 540 picture: 3% of it. Two pads take a third of the middle, the pinned drawer a third of the width. A widget is 5 mm wide. | D1, D2, D3 |
| 2 | **A bug:** the first edit after sqIDE starts never shows. The answer is taken for an old one (`act`, `have_edited_`), the message stays "...", and the next edit works from paths that are no longer right. | Sprint 1 removes the round trip |
| 3 | A tap on a widget moves the canvas and the palette sideways: the line saying what is selected has another width. | D1: fixed places |
| 4 | +Row, then a widget from the palette: it goes beside the empty cell, not into it. Under a two-column row, +Row makes two empty cells and the palette adds a third. | D5, `Where::into` |
| 5 | Nothing says where a palette tap will put a widget. | D5 |
| 6 | Properties cover the whole editor, so a change is never seen while it is made. Eleven rows for a label, most empty; Save is at the bottom, under the keyboard. | D4 |
| 7 | The bind list offers addresses that cannot be bound (`dice.clear`, a `do`), and style is a field with no list. | D8 |
| 8 | A palette drop that misses by a finger goes to the end of the last row, without a word. | D6 |
| 9 | Nothing shows the rows. | Sprint 3 |

**Does the sprint order hold?** Yes: 1 to 4 as planned. One thing had to come
with Sprint 3 that the plan only names as a task, the landscape arrangement:
an outline beside a 3% preview would help nobody. Nothing from Sprints 5 to 7
is needed to build the screen. A new address still has to be typed into
names.json in Code first (Sprint 5).

## Decisions

**D1. Four fixed places, and nothing between them moves.** Sideways: a bar
along the top (the screen's name, where the selection is, Undo, Redo, views),
the outline on the left, the preview in the middle, the selected thing's
properties on the right, the commands under the first two. Their edges depend
on the window's size alone, never on words in them. SpriteStudio's landscape
editor has the same parts: the frames, the canvas, the settings.
Upright, the same parts are stacked, and the outline and the properties share
one place. "Just landscape" is the design's aim; upright only has to work.

**D2. The pads are off.** His answer to question 3: a setting, off by
default. The camera pad goes with the pointer pad, in the same setting: a drag
pans and a pinch zooms, as on any canvas.

**D3. The preview fits the screen's width first.** An upright phone's screen,
whole, in a sideways phone's middle is 40% of its size. Across, it is nearly
life size, and a drag shows the rest. Fit goes between the two.

**D4. Properties change the screen as they are changed; there is no Save.**
Undo is the way back (guidelines: "Changes are written as they are made where
they can be undone in a tap"). Words show at each letter and are one undo
step; a choice shows at once; an address or a tap is written on Enter or when
the field is left. A wrong one stays in the field to be put right, and the
message under the properties says why: one place for every message, always two
lines tall, so no line of the properties moves for it.

**D5. Add says where.** The palette opens over the preview from Add or from
the outline's +, with where it will go written on it and four choices: before,
after, in a row above, in a row below. An empty cell or a + already says
where. It closes when one is chosen, and what was added is selected.

**D6. A drop goes only to a target that is drawn.** Dropped on nothing, it
goes nowhere and says so.

**D7. A widget is held first, then dragged** (his answer to question 2). The
hold selects it, so one hold and drag moves any widget; held and let go, it
opens the commands' menu, as a right-click does. The same on the preview and
in the outline. A drag with no hold pans, or scrolls.

**D8. Lists offer only what fits.** bind: addresses that carry `state` of a
type the widget shows. tap: `do` addresses, screens, panes. style: the look's
names for that widget. A typed value still goes through the build's check.

**D9. Hug, Fill, Grow: three words, not four combinations.** In squared a cell
that grows also stretches its widget (`child_width` in `gui/src/table.cpp`),
so `grow` with and without `fill` look the same. Hug is its own size, Fill its
column's width, Grow the spare room. One key is written for each.

**D10. The arrows go one step you can see.** Left and right: past the
neighbour. Up and down: a widget among others gets a row of its own; one alone
joins the next row. Four buttons reach every place, and the opposite arrow
takes back each step. A selected row moves whole.

**D11. A row goes with its last widget.** No command leaves an empty row; the
build refuses one.

**D12. Two handles in place of three, outside the widget.** The right edge
sets the width (Hug, Fill, Grow, then 2 columns, 3, ...), the bottom edge the
height; each says its word while it is dragged. A handle is touched in a 48
unit square centred off the edge, so holding the widget never catches one,
and a tap on it is still a tap.

**D13. Edits run on the UI thread, saving on the model's.** The text is
spliced, compiled and shown in the frame of the touch: no process, no other
layout read. 0.2 ms for a layout of 120 widgets on the build machine. The file is written after, whole and renamed into place, by the
model's part, so storage that is slow never holds a frame.

**D14. A file changed elsewhere is never overwritten.** Before a write, the
file is compared with what the editor last read. Changed (saved in Code), it
is read again, its new text one step in the history, so even that can be
undone.

**D15. sqIDE carries sqgui's three edit modules** (`sqgui.edit`,
`sqgui.structure`, `sqgui.history`: the standard library only), copied by
`tools/vendor_sqgui.sh` as squared is: "keep it linked". The program `sqgui`
stays for scripts and for New, Rename, Landing and Add settings.

**D16. The outline is sqIDE's.** Rows of cells are the GUI editor's alone;
squared's `Tree` is a list of single lines. It moves to squared when a second
app needs it.

**D17. Left out, on purpose:** copy and paste between screens, New address
with its handler, sample data, font sizes, multi-select (Sprints 5 to 7 and
the Should list). Duplicate covers the common case.

**D18. A field's first tap chooses all it has.** A new widget comes with
words ("Button") that nearly always change. Typing replaces them; a second
tap puts the caret in them. squared's `TextField::set_select_on_focus`.

**D19. The preview is laid out as the phone lays it out.** 720 units across,
where the old one had 360: it showed widgets twice their size, and the audit
measured the wrong screen. The ground is the look's own.

**D20. The palette has every layout widget a hand can use:** Progress, Flow
and Scroll were missing. A Number starts with whole steps.

**D21. A button's Tap offers `push settings` before the app has it.** Chosen,
it is added to the app first (`sqgui add settings`), then set. The old way was
a card in the drawer that had to be found before the button.

**D22. A container is named by the first thing in it** (`log...`), a custom
node by its name's end, a widget that shows a value by the value's. sqgame's
HUD is a stack of six tables: six tiles saying "table" told nothing.

**D23. Column is one button with two choices,** add one after, delete it with
its widgets. Two buttons that look alike and differ by a delete are one tap
from a surprise.

**D24. Upright, what is typed in is at the top,** the preview under it, the
commands by the thumb. The keyboard has the bottom half, and nothing moves
out of its way.

**D25. Back is one step, and closes what is open first.** This was wrong in
squared, in every app: a menu open, Back closed it and left the screen too.
Fixed there (1.76.0).

**D26. Undo after a restart is a setting, off** (his answer to question 8,
"Allow either as an option"). Kept beside the workspace's other build files,
so clearing a stale build clears it.

## The same screen again (2026-12-30)

The dice roller's screen, built in the new editor by touch alone, on the same
host at the same size, no JSON opened:

| | Before | After |
|---|---|---|
| Touches | 25, and not done | 39, done |
| Rows done | 2 of 6 | 6 of 6 |
| Widgets that landed in the wrong place | 3 | 0 |
| The preview, of the picture's width | 8% | 49% |
| Parts of the screen that moved after a tap | the canvas and the palette | none |
| First edit after a start | never shown | the next frame |

39 is: 8 widgets added (2 taps each), 6 words and 1 list of items typed (1
tap each), 6 addresses chosen (2 taps each), one drag, one handle, and the
taps that choose what they act on. sqIDE's test/editor_touch_test.cpp does
the same work as events, every run of the tests, and fails if a tap moves any
part of the screen.

**Not checked:** nothing here has run on a phone. What to look for there:
whether 48 units is enough for a finger on the rows, whether the keyboard
covers a field, and how a hold feels.

**Still clunky:** a new address is typed into names.json in Code (Sprint 5);
no copy between screens (Sprint 6); a bound label shows its own words, not a
sample value; a game's own widgets show as their names.
