# The GUI editor: research

Date: 2026-12-17
Status: Research, for the plan. Nothing here is decided.

Scope: sqgui (the layout compiler, viewer and edit commands) and sqIDE's GUI
editor screen. The question is what a GUI editor for squared should be. Jesse
has not used a GUI builder much, so this looks at the tools that have one:
Godot, NetBeans, Visual Basic and VBA, then Lazarus, Qt Designer, Android
Studio, Glade and Cambalache, Compose and Flutter, Figma, libGDX's Scene
Composer, App Inventor and Sketchware. Each claim about another tool links
its source. Each claim about squared gives a file and line.

Source commits read: godotengine/godot `a7f39f70` (2026-12-17),
apache/netbeans `676b87a9` (2026-12-17), freepascal.org/lazarus `c17b6e48`
(2026-12-17), sqIDE `6fc2577`, sqgui `8cf76a3`.

---

## Summary

1. **Every tool that lasted puts widgets in layouts, not at points.** Qt
   Designer says a form must have layouts, and that a widget in a layout
   cannot be moved or sized by hand. Godot's containers override their
   children's position and size. Figma's auto layout and Compose work the
   same way. Free placement (VB6) gave forms that did not resize, and
   NetBeans' "free design" hides a constraint solver of about 24,000 lines.
   squared is already layout-first: rows of cells, as libGDX's Table. Keep
   it that way, and make the editor say so.

2. **The real gap is the mental model, not the widgets.** A user has to know
   one rule: a screen is rows; a row is cells; a cell holds one widget at its
   preferred size unless it grows or fills. The editor shows widgets, but it
   does not show rows, cells, columns or spans. Qt draws layouts as red
   frames, Android has a Blueprint mode, Scene Composer has an Outline mode,
   and Godot puts a "this node is a child of a container" note at the top of
   the inspector. squared needs a structure view like these.

3. **Touch editing is the hard part, and Godot's users say so.** Godot's
   Android editor has open proposals about missed taps on small handles, the
   wrong node getting selected, and multi-select. One of them asks for a
   "Virtual Mouse Mode", which sqIDE already has (the track pad). App
   Inventor's phone users ask for pinch zoom, and they move components by
   accident while scrolling. Two rules come out of this. Never let a scroll
   or a tap move a widget. Make every structural edit an explicit command
   with a large target.

4. **Latency is self-inflicted.** Each edit in sqIDE starts the `sqgui`
   program with `popen`. Then sqIDE reads every layout again, reads the
   palette's descriptors again, and builds the preview from scratch
   (`editor.cpp:481-582`, `3300-3345`, `1023-1028`). The edit code is
   already a C++ module (`sqgui/src/edit.cppm`). If it runs inside sqIDE on
   a file held in memory, an edit becomes a string splice plus one compile,
   with no new process.

5. **Undo should be in memory, with redo and merging.** sqgui keeps up to 50
   copies of the whole file on disk and has no redo (`sqgui/src/main.cpp:420-505`).
   Godot's undo manager merges a run of small changes into one action.
   NetBeans' layout model keeps undo and redo marks. App Inventor's users
   asked for undo after losing work to accidental deletes.

6. **The file format is already right, so keep it.** Several tools lock
   generated code: NetBeans' guarded blocks are hated, and VB's `.frm` mixes
   the form and its code in one file. Two tools get this right. WindowBuilder
   "never regenerates the entire source", and Lazarus' `.lfm` names its event
   methods, which live in ordinary code. squared's JSON layouts, its edits
   that keep every other byte, and `names.json` as the contract with the
   model are close to the best of these. Don't add generated C++ that people
   are told not to touch.

7. **Wiring events is where VB won its users, and squared has half of it.**
   In VB you double-click a button and type the handler. squared's `tap` is
   a telegram line, and `bind` names an address. The editor can pick an
   existing address, but it cannot make a new one, and it cannot make the
   model's handler. "Make the address, then open the model where it goes"
   would be squared's double-click.

8. **Preview at several sizes is a known win; sample data is the next
   one.** Android Studio has a Layout Validation tab and design-time `tools:`
   attributes. Compose has multipreview annotations and
   `PreviewParameterProvider`. sqIDE already has Sizes and an audit. It
   lacks sample values for bound addresses, so a bound label previews empty.

9. **Extensions: squared's widget descriptor is Qt's "promotion" and
   Godot's inspector plugin in one.** A code widget's `preview` stand-in is
   Qt's placeholder. Its typed `keys` drive the properties sheet, as Godot's
   `EditorInspectorPlugin` adds editors for property types. What is missing
   is the editor side for plugins such as sqgame: palette groups, property
   editors for new key types, and canvas tools.

10. **Recommended concept: structure first, canvas second.** On a phone the
    backbone should be an outline of rows and cells with explicit commands.
    The live preview is there to select and to check the result, not to drag
    things to a position. Raw JSON in Code, with a live preview, is the
    expert path, and nvim already gives it.

---

## Godot (the editor's UI tools)

**What it is.** Godot's editor is itself a Godot app built from Godot's
`Control` nodes. It edits scenes (`.tscn`) in a 2D canvas, a Scene dock
(tree) and an Inspector, and it has an Android port.

**How it works (from source).**

- *Two layout systems.* A `Control` is placed by anchors and offsets
  relative to its parent. A `Container` overrides that and places its
  children itself. `Container::fit_child_in_rect` sizes a child to its
  minimum unless it has `SIZE_FILL`, then positions it by its shrink flag,
  and resets rotation and scale
  ([scene/gui/container.cpp:133-178](https://github.com/godotengine/godot/blob/a7f39f70ebe0a8a03018e136473c2d10f0d344a7/scene/gui/container.cpp#L133-L178)).
  The docs say: "When a Container-derived node is used, all children Control
  nodes give up their own positioning ability", and manual changes are
  "ignored or invalidated the next time their parent is resized". Size flags
  are fill, expand, shrink (begin, center, end) and a stretch ratio
  ([Using Containers](https://docs.godotengine.org/fr/4.5/_sources/tutorials/ui/gui_containers.rst.txt)).
  This is squared's `grow`, `fill` and `align`, almost word for word.
- *The editor tells you which system applies.* `ControlPositioningWarning`
  sits at the top of a Control's inspector and says one of three things:
  "This node doesn't have a control parent", "This node is a child of a
  container. Use container properties for positioning", or "This node is a
  child of a regular control. Use anchors and the rectangle for positioning"
  ([editor/scene/gui/control_editor_plugin.cpp:50-71](https://github.com/godotengine/godot/blob/a7f39f70ebe0a8a03018e136473c2d10f0d344a7/editor/scene/gui/control_editor_plugin.cpp#L50-L71)).
  If you drag a container's child on the canvas, the manipulator warns:
  "Children of a container get their position and size determined only by
  their parent"
  ([scene/debugger/canvas_item_manipulator.cpp:1905-1907](https://github.com/godotengine/godot/blob/a7f39f70ebe0a8a03018e136473c2d10f0d344a7/scene/debugger/canvas_item_manipulator.cpp#L1905-L1907)).
- *The canvas.* Canvas editing has moved into a `CanvasItemManipulator`
  under `scene/debugger/`, so the same code works in the running game. It
  has tools (select, list select, move, scale, rotate, pivot, pan, ruler)
  and drag types for each edge and corner, the anchors, box selection and
  guides. A drag starts past an 8-pixel threshold
  ([canvas_item_manipulator.h:49-94](https://github.com/godotengine/godot/blob/a7f39f70ebe0a8a03018e136473c2d10f0d344a7/scene/debugger/canvas_item_manipulator.h#L49-L94)).
  Snapping can target the grid, guides, pixels, the parent, anchors, sides,
  centres and other nodes. Grid, guides and pixel are on by default
  ([editor/scene/canvas_item_editor_plugin.h:444-453](https://github.com/godotengine/godot/blob/a7f39f70ebe0a8a03018e136473c2d10f0d344a7/editor/scene/canvas_item_editor_plugin.h#L444-L453)).
  Nodes can be locked against selection and grouped (`_edit_lock_`,
  `_edit_group_`).
- *Undo.* Every change is an action: `create_action(name, merge_mode)`,
  then `add_do_method` / `add_undo_method`, then commit. The merge mode joins
  a drag's many steps into one undo
  ([editor/editor_undo_redo_manager.h:92-116](https://github.com/godotengine/godot/blob/a7f39f70ebe0a8a03018e136473c2d10f0d344a7/editor/editor_undo_redo_manager.h#L92-L116)).
- *Events.* The Node dock's connection dialog connects a signal to a method
  on a target node. It checks that the name is a valid identifier, offers
  the script's methods, and can make the method
  ([editor/scene/connections_dialog.cpp](https://github.com/godotengine/godot/blob/a7f39f70ebe0a8a03018e136473c2d10f0d344a7/editor/scene/connections_dialog.cpp)).
- *Saving.* A `.tscn` is a text scene "mostly human-readable and easy for
  version control"
  ([TSCN file format](https://docs.godotengine.org/en/4.4/contributing/development/file_formats/tscn.html)).
- *Plugins.* An `EditorPlugin` can take canvas input
  (`_forward_canvas_gui_input`), claim object types (`_handles`), add docks
  and add custom types. An `EditorInspectorPlugin` says which objects it can
  handle (`_can_handle`), then adds controls at the start, per category, per
  property and at the end of the inspector
  ([doc/classes/EditorInspectorPlugin.xml](https://github.com/godotengine/godot/blob/a7f39f70ebe0a8a03018e136473c2d10f0d344a7/doc/classes/EditorInspectorPlugin.xml),
  [doc/classes/EditorPlugin.xml](https://github.com/godotengine/godot/blob/a7f39f70ebe0a8a03018e136473c2d10f0d344a7/doc/classes/EditorPlugin.xml)).
- *Touch.* The Android editor has a floating Touch Actions Panel whose
  buttons fire the editor's own shortcuts: Save, Delete, Undo, Redo, Cut,
  Copy, Paste and Tab
  ([editor/gui/touch_actions_panel.cpp:319-327](https://github.com/godotengine/godot/blob/a7f39f70ebe0a8a03018e136473c2d10f0d344a7/editor/gui/touch_actions_panel.cpp#L319-L327)).
  The release post lists double-tap-and-drag zoom, two-finger zoom and long
  press for the context menu. It says phones "may vary and be suboptimal"
  ([Android editor beta](https://godotengine.org/article/android_godot_editor_play_store_beta_release/)).

**What users and developers say.**

- Anchors confuse people. A Godot maintainer wrote: "The anchors and margin
  workflow is difficult to grasp for most users, and is hard to explain",
  and "most of the time people just use a preset"
  ([proposal 4994](https://github.com/godotengine/godot-proposals/issues/4994)).
  A newer proposal says the anchor/container split forces "complex, or at
  the very least not very convenient, workarounds", for example a button
  that should grow with its contents
  ([proposal 14222](https://github.com/godotengine/godot-proposals/issues/14222)).
  Other popular asks are margins and padding on any control
  ([812](https://github.com/godotengine/godot-proposals/issues/812)), a
  maximum size ([1802](https://github.com/godotengine/godot-proposals/issues/1802)),
  and a better way to present UI scaling ([2841](https://github.com/godotengine/godot-proposals/issues/2841)).
- Touch precision. "Users frequently end up selecting or moving unintended
  objects", and "even snapped grid dots and gizmo handles are too small".
  The proposal asks to "prioritize the currently selected object's gizmo
  handles", for bigger handle zones, and for an optional "Virtual Mouse
  Mode"
  ([proposal 14312](https://github.com/godotengine/godot-proposals/issues/14312)).
  Another user says a 200% editor scale fixes the targets but pushes panels
  off screen ([14309](https://github.com/godotengine/godot-proposals/issues/14309)).
- Multi-select on touch. A long tap (the right click) on a selection
  "DESELECTS EVERY NODE". The user asks for check boxes in the scene tree
  and a long tap that starts a "selection mode", "as most editable mobile
  lists do"
  ([proposal 15805](https://github.com/godotengine/godot-proposals/issues/15805)).
- The keyboard covers the editor
  ([76803](https://github.com/godotengine/godot/issues/76803)) and its touch
  panel ([123228](https://github.com/godotengine/godot/issues/123228)). The
  inspector is hard to scroll without a visible scroll bar
  ([121551](https://github.com/godotengine/godot/issues/121551)). A
  touchpad's right click did not work
  ([103486](https://github.com/godotengine/godot/issues/103486)).

**What squared should take.**

- The container model, which squared has already. Also Godot's honesty
  about it: one line at the top of the properties that says which rules
  place this widget ("In a table's cell: grow, fill, align and span place
  it").
- Undo actions with a merge mode, so a handle dragged through ten values is
  one undo.
- Selected-first hit testing: while something is selected, its handles win
  over anything under them.
- A small bar of command buttons that fire the same commands as the keys
  (the guidelines' "one set of commands").
- Inspector extension by key type, which squared's widget descriptor can
  drive.

**What to avoid.**

- Two layout systems for one node. Godot's maintainers want to remove
  theirs.
- A full-size desktop editor scaled down to a phone.
- A long press that both selects and opens a menu.

---

## Apache NetBeans GUI Builder (Matisse)

**What it is.** The Swing form designer in NetBeans, since 5.0. Its "free
design" lets you drop components where you want them, and it works out a
`GroupLayout` behind them.

**How it works (from source and docs).**

- The tutorial says you place components "as though you were using absolute
  positioning", and the builder "figures out which layout attributes are
  required and then generates the code for you". Guides appear while you
  drag, labels and fields snap to a shared text baseline, new components
  are anchored to the nearest edge or neighbour, and resizing is set by
  hand ([NetBeans quickstart](https://netbeans.apache.org/tutorial/main/kb/docs/java/quickstart-gui/)).
- The layout designer is `java/form/src/org/netbeans/modules/form/layoutdesign`:
  about **24,400 lines** of Java. `LayoutDragger.java` (1,996),
  `LayoutDesigner.java` (4,509) and `LayoutFeeder.java` (5,107) do the
  work. Its header calls its position-finding procedure "sort of out of
  date". The snap distance is 8 pixels
  ([LayoutDragger.java:138](https://github.com/apache/netbeans/blob/676b87a9741c922685709112432de7f4c20be8ca/java/form/src/org/netbeans/modules/form/layoutdesign/LayoutDragger.java#L138)).
  The test folder has dozens of cases per behaviour (`ALT_Baseline01..07`,
  `ALT_BorderPositions01..06`, ...).
- `LayoutModel` "manages an undo/redo queue for the layout, provides
  undo/redo marks, and allows to perform undo/redo to given mark"
  ([LayoutModel.java:28-37](https://github.com/apache/netbeans/blob/676b87a9741c922685709112432de7f4c20be8ca/java/form/src/org/netbeans/modules/form/layoutdesign/LayoutModel.java#L28-L37)).
- The form lives in a hidden `.form` XML file. The Java code generated from
  it sits in guarded blocks (`//GEN-BEGIN` / `//GEN-END`) that the editor
  will not let you change
  ([JMRI's notes](https://jmri.org/help/en/html/doc/Technical/NetBeansGUIEditor.shtml)).

**What users and developers say.**

- Praise: free design is easy to start with, and guides and baselines give
  tidy forms
  ([Oracle article](https://www.oracle.com/technical-resources/articles/javase/nb-guibuilder.html),
  [quickstart](https://netbeans.apache.org/tutorial/main/kb/docs/java/quickstart-gui/)).
- Lock-in: "it's a pain to not be able to edit text that's 2 lines from your
  cursor". The answers suggest deleting the guard comments, copying
  `initComponents` out by hand, or moving the `.form` file away. Each one
  loses the designer
  ([Stack Overflow 450727](https://kiwix.lema.org/stackoverflow.com_en_all_2023-11/questions/450727/bypassing-lock-on-generated-code-in-netbeans-6-5)).
  JMRI says the tool "can create code that is not ideally separated into
  human-maintained and generated Java code", and that the `.form` file
  "should not be edited by hand"
  ([JMRI](https://jmri.org/help/en/html/doc/Technical/NetBeansGUIEditor.shtml)).
- Eclipse's WindowBuilder took the opposite line: "The tool never
  regenerates the entire source for a file", and "Using special tags or
  marking code read-only would go against several of WindowBuilder's major
  design goals". It can read most hand-written code, but not widgets made
  in loops or by runtime conditions
  ([WindowBuilder bidirectional](https://help.eclipse.org/latest/topic/org.eclipse.wb.doc.user/html/features/bidirectional.html)).

**What squared should take.** Guides that show where a drop lands, as a
line in a gap, which sqIDE's `paint_gaps` already does. Undo with marks.
WindowBuilder's rule: change only what was touched. sqgui does this already
("a file opened and saved unchanged is byte for byte the same";
`sqgui/src/edit.cppm:1-13`).

**What to avoid.** Free placement over a hidden solver. It looks simple
but costs tens of thousands of lines and many tests, and the user cannot
see why a widget went where it did. Also avoid generated code that people
are told not to edit.

---

## Visual Basic 6 and the VBA UserForm designer

**What it is.** The classic RAD designer: a toolbox, a form, a Properties
window, and a code window per form.

**How it works.**

- You drag controls onto a WYSIWYG canvas. To add behaviour you "simply
  select it and choose a click event handler from a dropdown"
  ([Retool essay](https://retool.com/visual-basic)). Double-clicking a
  control opens its default event's handler.
- A `.frm` holds the form as nested `Begin VB.Form` / `Begin VB.CommandButton`
  blocks of `Name = value` lines. The event code follows in the same file,
  as `Private Sub Command1_Click()`
  ([VB6Parse: frm](https://scriptandcompile.github.io/vb6parse/technical/frm-format.html)).
  Binary values (pictures, long text, list items) go in a `.frx` with no
  header or index, referenced as `Icon = "Main.frx":0000`
  ([VB6Parse: frx](https://scriptandcompile.github.io/vb6parse/technical/frx-format.html)).
- The VBA UserForm Format menu: Align (lefts, centers, rights, tops,
  middles, bottoms, to grid), Make Same Size, Size to Fit, Size to Grid,
  Horizontal and Vertical Spacing (make equal, increase, decrease, remove),
  Group, Order (z-order), Center in Form. Alignment is relative to the
  control with the white grab handles
  ([VBA Format menu](https://learn.microsoft.com/da-dk/office/vba/Language/Reference/User-Interface-Help/format-menu)).
  Grid snapping can be turned on and off
  ([grid sizing](https://learn.microsoft.com/en-US/office/vba/outlook/Concepts/specifying-form-behavior/turn-on-or-off-sizing-controls-to-the-grid)).

**What users and developers say.**

- Loved for speed. It was "the pinnacle of GUI design/rapid prototyping",
  and "you've already created a functioning form with a database connection"
  before other tools had a message loop
  ([Hacker News thread](https://news.ycombinator.com/item?id=31282195)).
  It was "an immediate hit" ([Retool](https://retool.com/visual-basic)).
- Its limits, from the same thread: controls that "don't line up", windows
  that "either prevent resizing or do so badly", default names
  (`Command1`), an Object Inspector described as "very unintuitive", and
  forms whose code grew to thousands of lines
  ([HN](https://news.ycombinator.com/item?id=31282195)).
- Microsoft "left everybody's VB6 code completely stranded"
  ([Retool](https://retool.com/visual-basic)).

**What squared should take.** The handler is one gesture away. The
properties are a flat, typed list. A palette is a few groups. Name things
when you make them: ask for an address or a name instead of leaving
`Button1`.

**What to avoid.** Absolute coordinates (VB's forms did not resize). Code
in the form file. A binary sidecar file. squared's JSON plus `names.json`
already avoids all three.

---

## Lazarus and Delphi (form designer)

**What it is.** An open-source Delphi-style RAD IDE for Free Pascal. Its
designer is the nearest open-source relative of VB's.

**How it works (from source).**

- Forms are `.lfm` text: nested `object Name: TClass ... end` with
  properties. Events are named methods: `OnClick = ReferenceSideButtonClicked`
  ([anchoreditor.lfm:146](https://gitlab.com/freepascal.org/lazarus/lazarus/-/blob/c17b6e4821f04ce1e3f96c6705c50dc8492e05c1/designer/anchoreditor.lfm)).
  The method is ordinary code in the `.pas` unit
  (`procedure TAnchorDesigner.ReferenceSideButtonClicked`, `anchoreditor.pas:839`).
  There are no guarded blocks: the form names a method, and the code is
  free text.
- Layout is anchors to sides of siblings plus border spacing
  (`AnchorSideTop.Control = TopGroupBox`, `AnchorSideTop.Side = asrBottom`,
  `BorderSpacing.Top = 2`), edited in an Anchor Editor dialog
  ([anchoreditor.lfm](https://gitlab.com/freepascal.org/lazarus/lazarus/-/blob/c17b6e4821f04ce1e3f96c6705c50dc8492e05c1/designer/anchoreditor.lfm)).
- The designer draws guide lines and snaps to them
  (`controlselection.pp`, `TGuideLineType`, `FindNearestLeftGuideLine`).
  It has dialogs for align, size, scale and tab order (`aligncompsdlg`,
  `sizecompsdlg`, `scalecompsdlg`, `taborderdlg`).
- "JIT forms": each designed form gets a class that can change at runtime,
  so the IDE can add, rename and remove methods while the form shows
  ([jitforms.pp header](https://gitlab.com/freepascal.org/lazarus/lazarus/-/blob/c17b6e4821f04ce1e3f96c6705c50dc8492e05c1/designer/jitforms.pp)).

**What squared should take.** The form names its handlers, and the code is
the programmer's. squared already has this shape: `tap: "do settings.reset"`
names an address, and the model's C++ handles it. The editor's job is to
make the address and open the code. It should never write the handler
body. A tab-order tool also fits the Motif guideline on keys.

**What to avoid.** Sibling anchors on a phone. They are hard to read and
hard to touch.

---

## Qt Designer

**What it is.** Qt's form designer for widgets. It saves `.ui` XML, which
`uic` turns into C++ or which `QUiLoader` reads at runtime.

**How it works.**

- Layouts come first. "Qt Widgets Designer requires widgets to be placed in
  layouts before a form is used." Once in a layout, widgets cannot be moved
  or sized by hand. You select widgets and apply a horizontal, vertical,
  grid or form layout (Ctrl+1 to Ctrl+6). Break Layout (Ctrl+0) undoes it.
  A layout shows as a red frame and as an object in the inspector. "A blue
  cursor is displayed in the layout as an object is dragged over it". "A
  top level layout is necessary to ensure that your widgets will resize
  correctly". Spacers give layouts hints
  ([Using Layouts in Qt Designer](https://doc.qt.io/qt-6/designer-layouts.html)).
- Signals and slots mode (F4): drag from the source widget to the target,
  then pick the signal and slot in a dialog. Connections show as arrows you
  can edit or delete
  ([connection mode](https://doc.qt.io/qt-6/designer-connection-mode.html)).
- Custom widgets come two ways. *Promotion*: a standard widget stands in,
  and generated code uses your class, but you see the placeholder. A
  *plugin*: the real widget draws in the designer, if the plugin is on the
  search path
  ([custom widgets](https://doc.qt.io/qt-6/designer-using-custom-widgets.html)).

**What users and developers say.** Most forum threads are about the layout
rule: forms that collapse into a corner, or a layout added twice. In one
thread, generated code put a grid layout straight on a `QMainWindow`, which
already has its own layout
([Qt forum 80084](https://forum.qt.io/topic/80084/design-crushing-to-corner-and-failing-to-layout-pyqt5)).
A Qt Centre thread asks "Why does Designer alter my UI upon Save/Load"
([qtcentre 3686](https://qtcentre.org/threads/3686-Why-does-Designer-alter-my-UI-upon-Save-Load)).

**What squared should take.** Layouts drawn as frames you can select.
"Wrap in" and "unwrap" (Qt's lay out and break layout) as commands. The
promotion-or-plugin split, which squared's descriptor already has (a code
widget's `preview`, or a component's real `layout`). Connections are drawn
as part of the form.

**What to avoid.** A layout that can be missing. In squared every screen is
a table, so it cannot be.

---

## Android Studio Layout Editor, and Compose previews

**What it is.** Google's XML view editor (ConstraintLayout first), and the
preview tooling for Jetpack Compose, which has no visual editing.

**How it works.**

- Code, Split and Design modes. Design, Blueprint ("only outlines for each
  view") or both, cycled with `B`. A component tree. An attributes panel
  split into *declared* attributes and *common* ones. Device, orientation,
  theme, API level and language pickers. Sample data goes in `tools:`
  attributes that apply only to the preview (`tools:srcCompat`). There is a
  Layout Validation tab for reference devices, colour blindness and font
  sizes, plus Infer Constraints and Autoconnect
  ([Develop a UI with Views](https://developer.android.com/studio/views/layout-editor)).
- Compose: `@Preview(device=..., widthDp=..., fontScale=..., uiMode=...)`,
  multipreview annotations (`@PreviewScreenSizes`, `@PreviewFontScales`,
  `@PreviewLightDark`), and `PreviewParameterProvider` for sample data with
  readable names. Interactive mode lets you tap the preview. Clicking an
  outline goes to the code. There is no drag-and-drop editing
  ([Compose previews](https://developer.android.com/develop/ui/compose/tooling/previews?authuser=3)).

**What users and developers say.** Google's own Project Marble post found
"several performance and error prone usability issues" that pushed people
to write XML by hand. It also found: "it is especially difficult to see
where the arrows point in a complex layout", constraints removed by
accident while selecting, zoom controls nobody found, and little trust in
the constraint widget "because it gave little feedback". Their fixes were a
Constraints section in the attributes panel, no more flashing dots, safer
deletion and always-visible resize handles. They note the design surface
depends on fast builds
([Project Marble: Layout Editor](https://medium.com/androiddevelopers/android-studio-project-marble-layout-editor-608b6704957a)).

**What squared should take.**

- *Declared first*: the properties sheet lists what the file sets, then
  "add a key".
- A Blueprint mode: rows, cells and spans as outlines, with each empty
  `space` and each hidden-by-`when` cell labelled.
- Sample data for the preview kept outside the layout (see Gaps).
- Validation at sizes and font scales. sqIDE has the sizes and the
  audit; font scale is missing.
- Preview to code: tap a widget, then go to its line in the JSON.

**What to avoid.** Arrows between widgets as the main way to show
relations. A drag that can delete a relation.

---

## Glade and Cambalache (GTK)

**What it is.** Glade was GTK's designer. Cambalache is its replacement for
GTK 4, by the same maintainer.

**How it works.** Glade relied on `GtkContainer` to walk the widget tree,
and GTK 4 removed it ("GtkContainer does not exists anymore in which we
rely a lot")
([xjuan's blog](https://blogs.gnome.org/xjuan/?p=5722)). GNOME's position
is that "Glade will neither be ported to nor support GTK 4"
([GNOME Discourse](https://discourse.gnome.org/t/plan-about-gtk4-support-of-glade/5965)).
Cambalache has its own data model, independent of GtkBuilder, and renders
the UI in a separate process (Merengue), so a crash loses no data. The two
processes talk JSON over stdin and stdout. It has an undo/redo stack with
"History command compression and grouping"
([Merengue](https://blogs.gnome.org/xjuan/2021/05/18/merengue-cambalaches-workspace/)).

**What squared should take.** The editor's model should not depend on the
widget toolkit's internals. squared's editor works on the JSON and the
compiled node table, not on live widgets, which is right. Group history
commands.

**What to avoid.** Depending on a toolkit's internal containers. That is
what broke Glade.

---

## Figma auto layout

**What it is.** The layout model in Figma frames, close to CSS flexbox.

**How it works.** A frame flows its children horizontally, vertically, in
a wrap or in a grid. Each child is *Hug contents*, *Fill container* or
*Fixed*. The frame has a gap and padding, and alignment is set on the
parent: "you can't control the alignment of the objects individually".
Shift+A wraps the selection in auto layout. Dragging into a frame shows a
blue indicator, and arrow keys reorder children
([horizontal and vertical flows](https://help.figma.com/hc/articles/31289464393751),
[auto layout](https://help.figma.com/hc/en-us/articles/360040451373)).

**What squared should take.** Three words a person understands, and one
wrap gesture. squared's `grow` + `fill` maps onto these. Hug is neither,
Fill is `grow` and `fill`, and Fixed has no key yet. The editor can show
Hug, Fill and Fixed as one Choice per axis and write squared's keys. Also
take Shift+A ("wrap in a table or flow") and reorder by arrow keys.

**What to avoid.** Alignment on two levels. Figma sets it on the parent;
squared sets it per cell. Pick one and say so. squared's per cell is fine.

---

## libGDX Scene Composer (Skin Composer)

**What it is.** A WYSIWYG prototyper for libGDX scene2d Tables, the model
squared's Table is close to.

**How it works.** A path bar at the bottom shows where you are in the actor
tree, and serves as the tree. Boxes are drawn around each selectable child
in the preview. Clicking outside the selection, or a parent in the path,
goes up a level. "Set Widget" puts a widget in a cell. Cells are added or
duplicated from the cell view. An "Outline" view shows the cells' debug
lines. View >> Live turns off click navigation so the scene works as a real
UI. It has undo and redo, and exports JSON or Java
([Scene Composer wiki](https://github.com/raeleus/skin-composer/wiki/Scene-Composer)).

**What squared should take.** This is the closest model to squared's and
it is small: a path bar, up a level, a cell-centred editor, an outline mode,
and a live mode. sqIDE has the path (the title line), double tap for the
parent, and Preview. It lacks the outline mode and cell commands beyond
add and remove row and column.

---

## Touch-first builders: App Inventor, Sketchware, Godot on Android

- **Sketchware** (an Android app that builds Android apps on the phone).
  You "long-click and drag" a widget from the palette. Widgets stack
  vertically by default, so you use Linear(H) and Linear(V) to arrange
  them, and a ScrollView holds one child. Properties appear at the bottom
  of the screen once a widget is placed
  ([Sketchware docs](https://sketchwaredocs.gitbook.io/home/introduction/designing-and-programming-your-app),
  [basic design](https://sketchware-docs.vercel.app/docs/basic-design.html)).
  The lesson: one container idea (a line of things, nested) is enough on a
  phone.
- **MIT App Inventor's mobile UI** (2025). About 10% of web-editor users
  are on a phone. Testers found the mock screen "hard to zoom or scroll",
  dragged components by accident while navigating, wanted "a pinch zoom",
  called it "the fat fingers problem", wanted Back to work "within nested
  Arrangements", and asked for cursor cues that show what a drag will do
  ([App Inventor community](https://community.appinventor.mit.edu/t/take-a-look-app-inventor-mobile-ui/174201)).
  On the desktop designer, users asked for undo and an operation history
  after accidental deletes, for Delete to work in the preview and not just
  the tree, and for multi-select
  ([usability thread](https://community.appinventor.mit.edu/t/suggestions-for-improving-the-usability-of-the-app-inventor-ide/3813)).
- **Godot on Android**: see Godot above. In short: small handles, the wrong
  node selected, multi-select, the keyboard covering things, a virtual mouse
  asked for, and a long press that means right click.

**What squared should take.** The same rule from all three. Scrolling,
panning and zooming must never edit. Moves need an explicit start (a held
handle, a Move button, a grab after selection) and a visible target. Back
goes up a level before it leaves the screen. Properties go at the bottom,
or at the top when the keyboard is up.

---

## Live preview from code: Compose and Flutter

Flutter's hot reload injects changed Dart into the running VM and rebuilds
the widget tree, and "the current state of the app is preserved". It works
in debug mode only and needs a restart for native code
([Flutter hot reload](https://docs.flutter.dev/tools/hot-reload)). Compose
previews render from code and are never edited visually (above).

**For squared.** A layout file is data, so a running app could read a
changed file again (LayoutBook already compiles one at a time) and rebuild
just that screen, keeping the model. Give this to the Code tab: edit
`settings.json` in nvim, save, and the preview updates. This "text first"
path costs little, because the preview and the checks already exist.

---

## sqgui and sqIDE's editor today

### What a layout is

- A screen or pane is a JSON file, `sq_app/layouts/<name>.json` (or
  `sq/layouts/`): `rows`, each an array of cells, each cell one node. Nested
  `table`, `scroll` (one node), `stack`, `flow`, `tabs`, `drawer`, `list`
  (one `row`) and `custom` nodes. A node takes cell keys (`grow`, `fill`,
  `pad`, `align`, `span`, `when` per width class) and its own keys (`text`,
  `bind`, `tap`, `style`, `icon`, ...). An unknown key is an error, not
  ignored
  (`squared/.../docs/programmer/layouts.md`, "A layout file").
- `names.json` declares every model address with its type and verbs. Binds
  and taps are checked against it. A tap is one text line: `do`, `set`,
  `push`, `replace`, `back`, `open`, `close` or `quit` (layouts.md, "Taps").
- The build (`sqgui-gen`) compiles every layout into a constant node table
  in read-only data. A `LayoutNode` is 32 bytes
  (`squared/.../gui/layout.cppm:95-135`). `LayoutBook` reads an app's
  layouts for the build, sqgui and sqIDE alike, so all three report the
  same problems (layouts.md, "LayoutBook").
- `instantiate` builds widgets from the table. `LayoutView` shows a layout
  in an editor: nothing acts, a camera pans and zooms, a node is selected by
  touch or by a pointer steered from elsewhere, and a list shows 3 rows
  (`squared/.../gui/layout_view.cppm:25-70`).

### How sqgui edits

- Commands: `set`, `unset`, `insert`, `remove`, `move`, `batch`, `undo`,
  `new`, `landing`, `add`, `rename` (`sqgui/src/main.cpp:1-23`, `53-95`).
- `sqgui.edit` finds a value's bytes by its path (`rows[1][0].text`) and
  replaces, adds or removes only those bytes, using the list's own
  separator (`sqgui/src/edit.cppm:1-60`). Every edit is checked as the
  build checks it. An edit the build would stop for is not saved unless
  `--force` is given.
- Undo keeps a copy of the file before each edit, up to 50, under
  `$XDG_STATE_HOME/sqgui/undo`. There is no redo (`main.cpp:420-505`).

### sqIDE's GUI editor screen

- Laid out like Pixel Studio, top to bottom: the file and selected path;
  the palette (a sideways scroller); the preview; a strip with two pads (a
  camera joystick with Lock and Zoom, and a pointer track pad); what is
  selected and the message; then the tools in a wrapping Flow
  (`sqide/docs/design.md`, "The GUI editor"; `editor.cpp:681-813`).
  Landscape puts the tools on the left and the palette on the right.
- *Palette*: Label, Button, Check, Field, Slider, Choice, Number, Help,
  Line, Table, Space, then the workspace's hand-made widgets from their
  descriptors (`palette.cpp:29-39`, `palette.cppm:1-11`). A tap inserts
  after the selection. A drag down into the preview drops where it lands
  (`editor.cpp:890-943`).
- *Selecting*: tap the preview, or move the pointer with the track pad and
  tap the pad. A double tap on the pad selects the parent
  (`editor.cpp:3393-3409`). A finger dragged to the pad's edge keeps the
  pointer moving (`1235-1265`). The pointer "jumping" was fixed in #183: a
  tap at the pad's edge band pushed the pointer before it landed. Now only
  a finger that has moved past the tap slop pushes, in a 10% band.
- *Drop targets*: on a `space`, the drop replaces it. On a cell's top or
  bottom quarter, it makes a new row above or below. Otherwise it goes
  before or after the widget (above or below in a vertical flow)
  (`drop_at`, `editor.cpp:2963-3001`). Gaps are painted faintly, with the
  target in the accent colour (`paint_gaps`, `1371-1440`).
- *Moving*: a touch within half a second of a tap that lands on the
  selected widget grabs it. Its drop is `move` (`moved`, `3375-3391`;
  `grabbed`, `3035-3085`; `move_to`, `3087-3176`).
- *Handles*: three on a table cell's widget: span (right middle), grow
  (bottom middle) and fill (bottom right). They are drawn inside the widget
  so a touch lands on them. Each snaps to a few values: span counts the
  cells passed, grow and fill turn on per axis past a handle's width
  (`handles_of`, `handle_value`, `1441-1536`).
- *Tools*: Edit (properties), Delete, Grow, Fill, Undo, add/remove row and
  column, Model, Preview, Sizes (`editor.cppm:250-264`).
- *Properties*: a sheet at the top, because the keyboard takes the bottom.
  Number fields for pad, span, min, max and step. Choices for grow, fill
  and align. An icon picker. Text fields with suggestions (names.json's
  addresses for `bind`; screens and `do` addresses for `tap`). Also
  tooltip, and help as a marker beside it (`properties.cppm:1-13`;
  `editor.cpp:1654-1778`, `1998-2097`).
- *Right drawer*: Screens (cards in flow order, the landing marked, panes
  each screen opens, New, Rename, Landing), Tree (every node, indented,
  tap to select), Model (names.json's addresses, how many widgets bind
  each, then Widget, Code, Types) (`editor.cpp:2420-2800`).
- *Audit*: squared's `gui::audit` at the shown size and classes: small
  targets, and a back, close or quit in the top third on a phone
  (`editor.cpp:1285-1300`).
- *Edit path*: an edit is a `do ed.edit` telegram. The model's `Editor`
  part builds a shell line and runs `sqgui --json --app ... VERB ...` with
  `popen`. Several fields go as one `batch` (`editor.cpp:481-582`). When
  the answer comes, `edited` calls `read_again`: `LayoutBook::read` for the
  whole workspace, `read_palette` for every descriptor, then a compile and a
  new preview (`3300-3345`, `1023-1040`).

---

## Gaps

### Conceptual gaps (what a user is supposed to think)

1. **No visible structure.** The canvas shows widgets but not the table
   behind them: rows, columns, cells, spans, empty spaces, hidden-by-`when`
   cells, or where a nested table starts. Godot's warning line, Qt's red
   frames, Android's Blueprint and Scene Composer's Outline all exist
   because people cannot guess this.
2. **No stated rule for placement.** Nothing on screen says "a widget takes
   its preferred size; grow takes spare room; fill stretches it in its
   cell". So grow and fill look alike to a new user. Their handles only
   show what changed after the drop.
3. **Selection is of a node, never of a row or a cell.** Many edits are
   about a row (insert one above, remove it, move it) or a column. Today
   these go through a widget and its path (`use_grid`, `editor.cpp:2148`).
4. **The canvas is both a viewer and an editor**, with one drag that pans
   and another that grabs (a touch soon after a tap). This is the mode
   confusion App Inventor's and Godot's touch users report.
5. **Events are text.** A tap is typed or picked as a line, and a new
   address cannot be made from the editor. VB's "select, pick event, write
   code" has no counterpart yet.

### Interaction gaps

| Area | Today | What the tools above do |
|---|---|---|
| Latency | A process per edit, then every layout and descriptor read again and a new preview | In memory: Godot's actions, NetBeans' model, Cambalache's history; files written on save |
| Undo | 50 whole-file copies on disk, no redo | Undo and redo in memory, merged runs (Godot), marks (NetBeans), grouping (Cambalache) |
| Multi-select | None | Shift and box select (Godot, VBA); check boxes or a long-tap selection mode asked for on touch (Godot 15805) |
| Clipboard | No copy, cut, paste or duplicate | Godot's touch panel has Cut, Copy and Paste; Scene Composer duplicates cells |
| Wrap and unwrap | None | Qt lay out and break layout; Figma's Shift+A |
| Structure view | Tree tab, a button a node | Component tree with problems marked (Android); path bar (Scene Composer) |
| Handles | Three, inside the widget, with relative snaps | Larger zones, and the selected item's handles first (Godot 14312); always visible (Marble) |
| Snapping | Only to cells; rows and columns by commands | Guides in gaps (NetBeans, Qt's blue line), which sqIDE has; edges and baselines do not apply to tables |
| Preview at sizes | Sizes: three classes side by side | Plus font scale, light and dark, colour-blind (Android validation, Compose multipreview) |
| Sample data | Bound values are empty; lists show 3 rows | `tools:` attributes (Android), `PreviewParameterProvider` (Compose) |
| Events | Pick an existing `do` address or navigation | Double-click to handler (VB), connect dialog that makes the method (Godot), connection mode (Qt) |
| Round trip with code | JSON is the source; C++ screens show as "from code" | WindowBuilder reads code too; Lazarus names methods |
| Live mode | Preview: the layout as the app shows it | Scene Composer's Live, Compose interactive mode |
| Back | Leaves the screen | Up a level first (App Inventor testers) |
| Text-first | JSON in Code; no live preview there | Compose and Flutter preview from code |

---

## Concept options

Three coherent ways a person could think about a squared GUI editor on a
phone. Each is measured against the priorities (RAM, speed, ergonomics,
extensibility) and the Motif guidelines (structure you can see, explicit
controls, predictable behaviour, one set of commands for all inputs).

### A. Structure first: an outline of rows and cells, with a live preview

The main surface is the layout as a list: each row a band, each cell a tile
with the widget's icon and words, nested tables indented. It is big enough
to tap (48 units) and scrolls like any list. The preview sits above it
(upright) or beside it (landscape). Tapping either selects the same node.
Every change is a command button on the selection: Insert before, Insert
after, New row above or below, Move left, right, up or down, Wrap in table
or flow, Unwrap, Duplicate, Delete, Properties. A long press on a tile
starts multi-select, with check boxes. Rows and cells can be selected
themselves.

- RAM and speed: cheapest. A list of a few hundred tiles, no hit testing
  in a scaled preview, no drag overlay.
- Ergonomics: precise on a phone. Every edit is named and findable
  (guideline 2). It maps 1:1 to sqgui's commands, and the same commands
  work in the terminal face and the CLI. It teaches the table model,
  because the table is what you look at.
- Weak spot: less "visual". People coming from Figma expect to drag on the
  picture.

### B. Canvas first, on rows and cells

The preview is the main surface, with a Blueprint overlay: cells outlined,
spans and grow and fill drawn as bars, empty cells shown. Insert targets
are drawn as + buttons in the gaps whenever the palette is open, instead of
being found by dragging. Moves start only from a Move button or a held
handle, never from a drag after a tap. Selection and handles get bigger
zones and the selected node wins hit tests. The track pad stays as an
option for precise picking.

- RAM and speed: moderate. Overlays per frame, and a hit test against the
  camera.
- Ergonomics: what people expect from a GUI builder. Risky on a 6-inch
  screen with nested tables: small targets, fingers over the work. Godot
  and App Inventor show this.
- Most of it exists today, so it is the shortest path to something.

### C. Text first, with a live preview

The layout is edited as JSON in the Code tab (nvim). Because of the "no
splits" rule, the preview is a tab of its own that reloads on save, or a
drawer over the code. The checks run on save and land in Problems. sqgui's
paths take you between preview and text (tap a widget, then go to its line;
put the cursor on a node, then select it in the preview). nvim does the
editing.

- RAM and speed: cheapest of all, using parts that exist (LayoutBook,
  LayoutView, nvim).
- Ergonomics: excellent for Jesse and other programmers; poor for anyone
  else. JSON on a phone keyboard is slow.
- This is Compose's and Flutter's answer. It suits the "nvim does the work"
  stance.

### Recommendation

**A as the backbone, with B's preview for selecting and checking, and C
for free.** On a phone the outline and commands are the dependable way to
edit. The preview shows the result and lets you select by touching, with
Blueprint as a toggle. Canvas dragging stays only where it is
unambiguous: palette drops onto drawn + targets, and handles on the
selected widget. C costs little (reload the preview on save) and gives the
expert path. One model of edits (sqgui's commands, in process) serves all
three faces, as the sqgui README promises ("Every face edits through the
same text commands").

---

## Candidate end-goal features

### Must

1. **In-process editing.** Link `sqgui.edit` and the checks into sqIDE. Hold
   the open file's text in memory, apply an edit as a splice, compile only
   that layout, and update the preview. Write the file on each committed
   edit with sqgui's write-and-rename. Target: an edit shows within one
   frame on a phone. Keep the `sqgui` CLI for scripts and the terminal
   face, on the same module.
2. **Undo and redo in memory**, per file, with merging (a handle drag is
   one step) and grouping (a batch is one step), and a visible history
   label ("Undo: move Button 'Start'"). Keep it in the editor's memory,
   capped by bytes. Keep sqgui's disk undo only for the CLI.
3. **Structure you can see**: an outline of rows and cells (concept A) and
   a Blueprint toggle on the preview. A row, a column and a cell can each
   be selected. Empty cells, spans and hidden-by-`when` cells are shown.
4. **The placement rule on screen**: one line at the top of Properties
   that says what places this widget ("In row 2, cell 1 of a table: it
   takes its own size; Grow takes spare room; Fill stretches it"). Grow
   and fill shown as Hug, Fill or Grow per axis, in words.
5. **Explicit structural commands**: insert before or after, new row above
   or below, move left, right, up and down, wrap in table, flow or scroll,
   unwrap, duplicate, delete. Every one is a button and a key (guideline
   4), and each is one undo step.
6. **No accidental edits**: pan, zoom and scroll never change the file. A
   move starts only from a Move command or a held handle. The selected
   widget's handles win over what lies under them, with 48-unit touch
   zones even when drawn small (guideline 5).
7. **Back goes up a level**: from a cell to its row, from a row to its
   table, then out of the editor. Escape does the same.
8. **Events, squared's double-click**: on a button's Tap, choose
   navigation, an existing address, or **New address**. New address adds it
   to `names.json` with the verb `do` and a type, then offers **Open in
   model**, which opens Code where the model should handle it. The editor
   never writes the handler body.
9. **The checks as you edit** (have it): an edit the build would stop for
   is not saved, and the reason is shown in the build's words.

### Should

1. **Multi-select** by a long press that starts a selection mode with check
   boxes, in the outline and on the canvas. Then Delete, Duplicate, Wrap,
   and setting one property on all.
2. **Clipboard**: copy, cut and paste nodes as JSON text, so a node can go
   between layouts, into Code, and back.
3. **Sample data**: values for bound addresses kept beside the layout (for
   example `layouts/<name>.sample.json`, never compiled), so a bound label
   shows "Jesse" and a list shows real-looking rows. Compose and Android
   both do this.
4. **More preview checks**: font scale, light and dark looks, Motif light
   and Motif dark side by side, beside the three Sizes.
5. **Text-first loop**: Code and the GUI editor share selection by path.
   Saving the JSON in nvim updates the preview.
6. **Properties: declared first**, then "Add a key" listing the rest for the
   widget's type (Android's split). Typed controls come from the widget
   descriptor for hand-made widgets.
7. **Tab order and focus**: a view of the order Tab follows, editable,
   which Motif's keyboard rule needs.
8. **Live mode**: the preview acts (buttons press, fields take text)
   against sample data, as Scene Composer's Live and Compose's interactive
   mode do. sqIDE's Preview is most of this.

### Could

1. Components made from a selection: "Make component" turns selected nodes
   into a `widgets/<name>.json` component with parameters (squared's
   descriptor already defines components).
2. A connections view: each button's tap drawn as an arrow to the screen
   it opens (the Screens tab's flow order already has the data).
3. Read-only preview of C++ screens built with `LayoutWriter`: run the
   screen's `build()` in a sandbox. Editing them, as WindowBuilder does, is
   far harder and not advised.
4. Landscape editing on a phone, if portrait proves enough first (an open
   question in `design.md`).

### Extension options

squared's widget descriptor (`squared/docs/design/widgets.md`, "Hand-made
widgets") already covers the palette for custom widgets and components.
The editor side for plugins (sqgame first) could have four hooks, each a
descriptor a plugin cartridge carries, read through `sq.tool` as sqIDE's
plugins are today (`plugins.cppm:1-20`):

| Hook | Like | Use |
|---|---|---|
| Palette group | Godot's `add_custom_type`, Qt plugins | sqgame adds "Game": a tile view, a HUD bar |
| Key editor (a property type's control) | Godot's `EditorInspectorPlugin::_parse_property` | A tile picker for a `tile` key; a colour for `color` |
| Canvas tool (input on the preview while active) | Godot's `_forward_canvas_gui_input` | Paint tiles on a tile view in the preview |
| Command | sqIDE's plugin commands (Ex names) | "Insert HUD", "Preview with game data" |

Keep to the descriptor-first rule: a plugin states its keys and stand-in
as data, so the editor never runs plugin C++ in its own process. This keeps
RAM low and a bad plugin cannot crash the editor, which was Cambalache's
reason for a separate process.

---

## Questions for Jesse

Only ones whose answers change the design. Each says what it would change.

1. **Who is the GUI editor mainly for?** (a) You, making sqIDE's and
   sqgame's screens, who could also write the JSON. (b) Someone new to
   squared who will never open the JSON. If (a), concept C and a lean A
   are enough. If (b), A and B both need polish, and the placement rule
   needs teaching on screen.

2. **On the preview, should a finger ever move a widget?** Option one:
   the preview only selects, and moves happen with buttons (Move left,
   right, up, down) or in the outline. Option two: you hold the selected
   widget, then drag it to a drawn target. The first never surprises; the
   second feels more like a GUI builder.

3. **Keep the pointer pad?** It gives precise picking (Godot users ask for
   exactly this), but it takes a strip of the screen and adds a second
   way to select. Alternatives are direct touch with pinch zoom, or the
   outline for small things.

4. **When you give a button a new action**, say "Reset settings", should
   the editor (a) only add `settings.reset` to `names.json` and open the
   model's C++ for you to write the handler, or (b) also write an empty
   handler in the model? (b) is VB's double-click. It means the editor
   writes C++, which risks surprises.

5. **Do sqgame's screens need things placed at exact spots**, such as a
   health bar pinned to a corner over the map, or is "a stack with
   alignment" enough? If exact spots are needed, squared needs an anchored
   container. Godot's maintainers regret anchors, so it would be one
   container type, not a property on every node.

6. **Should the preview show made-up values for bound addresses** (a name
   in a label, five rows in a list)? If yes, there is a sample file per
   layout to keep, never shipped.

7. **Portrait only on a phone at first?** Landscape doubles the layouts to
   test. The design doc already asks this.

8. **Undo after closing**: should undo survive leaving the editor or
   restarting sqIDE? If not, undo can live in memory only, which is
   simplest and fastest. git covers the rest.

---

## Sources

Local (read-only):

- `sqide/sq_app/src/ide/editor.cpp`, `editor.cppm`, `palette.cpp`,
  `palette.cppm`, `properties.cppm`, `plugins.cppm`; `sqide/docs/design.md`
- `sqgui/README.md`, `src/main.cpp`, `src/edit.cppm`
- `squared/packages/package.squared-core/tree/squared/docs/programmer/layouts.md`,
  `docs/programmer/adaptive.md`, `gui/layout.cppm`, `gui/layout_view.cppm`,
  `gui/track_pad.cppm`
- `squared/docs/guidelines/gui.md`, `docs/design/research/motif-mobile-gui.md`,
  `docs/design/widgets.md`

Source code read (shallow clones in a scratch folder):

- https://github.com/godotengine/godot (commit a7f39f70ebe0a8a03018e136473c2d10f0d344a7):
  `scene/gui/container.cpp`, `scene/debugger/canvas_item_manipulator.{h,cpp}`,
  `editor/scene/canvas_item_editor_plugin.{h,cpp}`,
  `editor/scene/gui/control_editor_plugin.cpp`, `editor/scene/connections_dialog.cpp`,
  `editor/editor_undo_redo_manager.h`, `editor/gui/touch_actions_panel.cpp`,
  `doc/classes/EditorPlugin.xml`, `doc/classes/EditorInspectorPlugin.xml`
- https://github.com/apache/netbeans (commit 676b87a9741c922685709112432de7f4c20be8ca):
  `java/form/src/org/netbeans/modules/form/layoutdesign/`
- https://gitlab.com/freepascal.org/lazarus/lazarus (commit c17b6e4821f04ce1e3f96c6705c50dc8492e05c1):
  `designer/` (`anchoreditor.lfm`, `anchoreditor.pas`, `controlselection.pp`, `jitforms.pp`)

Web:

- https://github.com/godotengine/godot-proposals/issues/4994
- https://github.com/godotengine/godot-proposals/issues/14222
- https://github.com/godotengine/godot-proposals/issues/812
- https://github.com/godotengine/godot-proposals/issues/1802
- https://github.com/godotengine/godot-proposals/issues/2841
- https://github.com/godotengine/godot-proposals/issues/3931
- https://github.com/godotengine/godot-proposals/issues/14312
- https://github.com/godotengine/godot-proposals/issues/14309
- https://github.com/godotengine/godot-proposals/issues/15805
- https://github.com/godotengine/godot/issues/76803
- https://github.com/godotengine/godot/issues/123228
- https://github.com/godotengine/godot/issues/121551
- https://github.com/godotengine/godot/issues/103486
- https://godotengine.org/article/android_godot_editor_play_store_beta_release/
- https://docs.godotengine.org/fr/4.5/_sources/tutorials/ui/gui_containers.rst.txt
- https://docs.godotengine.org/en/4.4/contributing/development/file_formats/tscn.html
- https://netbeans.apache.org/tutorial/main/kb/docs/java/quickstart-gui/
- https://www.oracle.com/technical-resources/articles/javase/nb-guibuilder.html
- https://kiwix.lema.org/stackoverflow.com_en_all_2023-11/questions/450727/bypassing-lock-on-generated-code-in-netbeans-6-5
- https://jmri.org/help/en/html/doc/Technical/NetBeansGUIEditor.shtml
- https://help.eclipse.org/latest/topic/org.eclipse.wb.doc.user/html/features/bidirectional.html
- https://retool.com/visual-basic
- https://news.ycombinator.com/item?id=31282195
- https://scriptandcompile.github.io/vb6parse/technical/frm-format.html
- https://scriptandcompile.github.io/vb6parse/technical/frx-format.html
- https://learn.microsoft.com/da-dk/office/vba/Language/Reference/User-Interface-Help/format-menu
- https://learn.microsoft.com/en-US/office/vba/outlook/Concepts/specifying-form-behavior/turn-on-or-off-sizing-controls-to-the-grid
- https://doc.qt.io/qt-6/designer-layouts.html
- https://doc.qt.io/qt-6/designer-connection-mode.html
- https://doc.qt.io/qt-6/designer-using-custom-widgets.html
- https://forum.qt.io/topic/80084/design-crushing-to-corner-and-failing-to-layout-pyqt5
- https://qtcentre.org/threads/3686-Why-does-Designer-alter-my-UI-upon-Save-Load (title only, from search)
- https://developer.android.com/studio/views/layout-editor
- https://medium.com/androiddevelopers/android-studio-project-marble-layout-editor-608b6704957a
- https://developer.android.com/develop/ui/compose/tooling/previews?authuser=3
- https://docs.flutter.dev/tools/hot-reload
- https://blogs.gnome.org/xjuan/?p=5722
- https://blogs.gnome.org/xjuan/2021/05/18/merengue-cambalaches-workspace/
- https://discourse.gnome.org/t/plan-about-gtk4-support-of-glade/5965
- https://help.figma.com/hc/articles/31289464393751
- https://help.figma.com/hc/en-us/articles/360040451373
- https://github.com/raeleus/skin-composer/wiki/Scene-Composer
- https://sketchwaredocs.gitbook.io/home/introduction/designing-and-programming-your-app
- https://sketchware-docs.vercel.app/docs/basic-design.html
- https://community.appinventor.mit.edu/t/take-a-look-app-inventor-mobile-ui/174201
- https://community.appinventor.mit.edu/t/suggestions-for-improving-the-usability-of-the-app-inventor-ide/3813

Blocked or unavailable: GitHub's REST API for single issues
(`api.github.com/repos/godotengine/...`) answered 403 ("GitHub access to this
repository is not enabled for this session"). GitHub issue search worked, and
issue text above comes from it. The TSCN page was too long for the fetch
tool, so only its description was read. No other host refused.
