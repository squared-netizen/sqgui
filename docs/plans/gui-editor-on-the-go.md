# The GUI editor on the go: the second pass

Status: in work, 2026-12-30. The editor of Sprints 1 to 4
([gui-editor.md](gui-editor.md)) ran on Jesse's phone. This is what he said,
what was measured, and what is built from it. Choices made on the way are
logged here (D27 on), after those of
[gui-editor-decisions.md](gui-editor-decisions.md).

## What he said (2026-12-30)

> Much better design. A few small polishing issues. The side docs need to be
> able to be hidden or reduced in size. The buttons along the edges, etc need
> to be sized for finger presses on normal smart phone screen. use mine as the
> model. This means they need to be a little bigger. Some response times where
> slow and the play button did not actually build the screen as it would look
> in the game with the bunker theme. The "tree" on the left looked less like a
> tree and more like a bunch of improperly sized buttons with wierd spacing.

> Its ok if those nodes where buttons (or similar) that expanded to context
> panes. Kind of like how the ones in sqgame work. like the gesture keys. The
> keys along the bottom can act like gesture keys and the top like buttons.
> Since swiping is easier towards the bottom and tapping being easy towards
> the top.

> The left side drawer is difficult to get to unless the widgets are zoomed
> in. Which means that the rest of sqide is difficult to get to.

> Lets try and make this THE gui editor for on the go mobile development.

And, on the picture before it: "all squared gui elements are available,
screens, panes, dialogs, all widgets, and that its possible to add widgets to
the widget palette".

## What was measured

His phone: 1080 by 2340 at 450 dpi, so 832 by 384 dp on its side. At 100% a
unit of squared's is 1.5 pixels there.

- **The buttons were 4 mm.** 48 units are 72 pixels, a sixth of an inch, half
  of what Android asks for (48 dp, about 9 mm; 7 to 10 mm is its range, 8 dp
  between). In his pictures sqIDE is zoomed out to about 75%, so that the
  editor's three columns fit: 3 mm. squared's "touch size" was a number of
  units, and says nothing about a finger.
- **What is slow is the build he installs.** `sqmake --debug install` compiles
  everything with -O0. A tap on `play` that takes 5 ms here optimised takes 12
  without, and a frame that is laid out again costs three times as much. On
  the phone, several times slower than this machine, that is a tap that skips
  frames.
- **The outline drew structure as furniture.** `play` is one stack of eight
  layers, each a table of spaces with one widget in it. Every table came out
  as rows of raised boxes, the empty ones as large as the full ones, with a
  "+ Row in ..." under each: 40 lines for 14 widgets.

## Research

The first study is [../research/gui-editor.md](../research/gui-editor.md). For
this pass:

- **Size.** [Android's accessibility
  help](https://support.google.com/accessibility/android/answer/7101858): 48
  by 48 dp, about 9 mm whatever the screen, 7 to 10 mm the recommended range,
  8 dp apart; the target may be larger than what is drawn.
- **Swipes in eight directions.** Kurtenbach and Buxton's [marking
  menus](https://billbuxton.com/MMUserLearn.html) are the gesture keys' idea:
  a menu that shows when held, a stroke once it is known. Two people used one
  in their daily work: a stroke took 0.18 s and 0.40 s, the menu 1.1 s and
  1.5 s, 4 to 7 times faster. Strokes were forgotten after days without them
  and came back through the menu; frequent commands were learned first; more
  than a dozen to a menu gets slow. So: the keys always say what each way
  does, holding shows it large, and what is used most is the plainest
  direction.
- **Phones.** Godot's editor on Android is a desktop's on a phone; the
  [forum's complaint](https://forum.godotengine.org/t/godot-android-version-ui/113872)
  is the one here: "too small and hard to use".
- **sqgame's HUD** (sqgame `docs/specs/hud.md`): keys at least 96 units, a tap
  and eight swipes each, held to see them all. The key is squared's own
  `SwipeKey`.

## What squared has and the editor did not

| | In a layout file | In the palette | After this pass |
|---|---|---|---|
| Label, button, check box, field, slider, progress bar, choice, number field, help, line, space, table, flow, scroll | yes | yes | yes |
| Image, stack, list, tabs, drawer | yes | no | yes |
| Toggle button, radio buttons, text area, selectable text, search bar, card, swipe key, joystick, track pad, tree | no | no | yes |
| Panes at an edge or in the middle | yes | New | New, with a picture of each |
| Dialogs: a question, a notice, a list to pick from | yes, by hand | no | New: a pane made ready |
| The Settings screen, the file dialog | C++ screens | a tap could add Settings | a tap opens either |
| Menus (`ContextMenu`), the commands sheet, tooltips | made by code as they open | no | not in a layout: they have no place in a screen, and what is in them is the model's |

`test/elements_test.cpp` in sqIDE reads squared's own list of node types and
fails when the palette lacks one, so the next widget squared gains cannot be
forgotten.

## Choices

**D27. A finger is 48 dp, whatever the zoom.** The bars, their buttons and the
keys are sized from the screen's dots an inch, not in units: `Ui::dp()`. Zoom
changes how big words are; it can no longer make a button too small to hit.
Rows of the tree and of the properties are 40 dp (7.5 mm) and as wide as their
dock.

**D28. The side docks hide, and their width is his.** A key in each bottom
corner shows or hides its dock. The grip on a dock's inner edge, dragged,
makes it narrower or wider; past its least it hides. Both are remembered. With
both away the preview has the whole width.

**D29. sqIDE's drawer opens from a button, top left.** The drawers' tags at
the screen's edges are gone from the editor: they were 14 units wide, under
the system's own edge gesture. The right drawer's pages (Screens, Model) open
from the screen's menu.

**D30. The tree is a tree.** squared's `Tree`: a line for each widget, its
icon and its words, what it holds under it, a mark that opens and shuts. The
row a widget is in is a number at the line's start, on the first of each row,
as an editor numbers lines. Empty cells are one dim line each. A layer that is
only a table around one widget is shown as that widget, with where it is
pinned. A tap chooses; held, a line opens what can be done with it.

**D31. The bottom is gesture keys, the top is buttons.** Six keys: Go, Add,
Move, Size, Wrap, Edit. Each a tap and swipes, its ways written on it. A swipe
goes where it points: Add's down is a row below, Move's left is left, Size's
right is wider. The four arrows and the row of small icons are gone. Everything
a key does is also in the menu a held widget opens, in words.

**D32. Play is the whole screen.** Nothing of the editor's is left but a small
way back. The layout is drawn as the app starts it: its own look, its own
widgets' pictures.

**D33. The app's look is read from its code,** as the screen it starts at is:
`set_default_look("look.bunker")` under its sources. More, Look shows it in
another. The editor keeps sqIDE's own look around it.

**D34. An app's own widget has a picture.** `widgets/NAME.json` says its size
and its words, `widgets/NAME.png` is what it looks like; the preview draws it
where the widget is. A debug build of the app makes them itself, from the
running widget: `sqmake pictures`, or More, Take pictures while it runs in the
play window. A widget without one is a quiet box with its name.

**D35. "Add widgets to the palette" is taken three ways,** since each is a
thing to want: what is chosen, saved as a widget to stamp again (a group; a
copy goes in, so nothing new is needed in the app); a widget written in C++,
which the palette finds by itself in the app's code; and one from a plugin's
`widgets/` folder.

**D36. Debug builds are compiled with -Og.** They still stop at breakpoints
and name every function. Set in the template, so every app's are.
