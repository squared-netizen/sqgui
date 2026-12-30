#!/usr/bin/env bash
# test/edit.sh SQGUI: sqgui's editing commands (phase 3) on a copy of the test
# app: set, unset and undo change only the bytes of the value they touch,
# refuse an edit the build would stop for, and undo back to the file's bytes.
set -euo pipefail
sqgui=$(realpath "$1")
here=$(cd "$(dirname "$0")" && pwd)
work=$here/../build/test/edit
rm -rf -- "$work"
mkdir -p "$work"
cp -r "$here/gen" "$work/app"
export XDG_STATE_HOME=$work/state
file=$work/app/layouts/settings.json
cp "$file" "$work/original.json"
ok() { printf '  ok   %s\n' "$1"; }
die() { printf '  FAIL %s\n' "$1" >&2; exit 1; }
s() { "$sqgui" --app "$work/app" "$@"; }
# The lines that differ from the original, as diff prints them.
changed() { diff "$work/original.json" "$file" | grep '^[<>]' || true; }

s set settings 'rows[1][0].max' 20 > /dev/null
[ "$(changed | wc -l)" = 2 ] || die "set: one line changed: $(changed)"
changed | grep -q '^> .*"min": 0, "max": 20, "step": 0.5' || die "set: the value in place: $(changed)"
[ "$(s get settings 'rows[1][0].max')" = 20 ] || die "set: get reads it back"
ok "set: replaces only the value's bytes"

s set settings 'rows[1][0].note' 'Volume, loud' > /dev/null
changed | grep -q '"fill_x": true, "note": "Volume, loud" }' || die "set: a new key: $(changed)"
[ "$(s get settings 'rows[1][0].note')" = 'Volume, loud' ] || die "set: text becomes a string"
s unset settings 'rows[1][0].note' > /dev/null
changed | grep -q '"fill_x": true }' || die "unset: the key and its comma: $(changed)"
ok "set adds a key after the last; unset removes it and its comma"

before=$(cat "$file")
! s set settings 'rows[1][0].bind' nope.thing 2> "$work/err.txt" || die "set: an unknown address saved"
grep -q 'nope.thing is not in names.json' "$work/err.txt" && grep -q 'not saved' "$work/err.txt" ||
    die "set: the build's words: $(cat "$work/err.txt")"
[ "$(cat "$file")" = "$before" ] || die "set: the refused edit left the file changed"
! s set settings 'rows[9][0].max' 1 2> /dev/null || die "set: past the end"
ok "set: refuses what the build would stop for; the file as it was"

s --force set settings 'rows[1][0].bind' nope.thing > /dev/null 2>&1 || die "set --force"
! s check > /dev/null || die "set --force: check finds the problem"
s undo settings > /dev/null
s undo settings > /dev/null
s undo settings > /dev/null
s undo settings > /dev/null
cmp -s "$work/original.json" "$file" || die "undo: the original's bytes: $(changed)"
! s undo settings 2> /dev/null || die "undo: nothing left"
ok "undo: each edit back, to the original's bytes"

s set settings 'rows[1][0].max' 7 > /dev/null
printf '\n' >> "$file"
! s undo settings 2> "$work/err.txt" && grep -q 'changed since' "$work/err.txt" ||
    die "undo: a file changed by hand"
ok "undo: refuses a file changed since sqgui's edit"

# 0.4: insert, remove, move: lists' elements, each list's own separator.
cp "$work/original.json" "$file"
s insert settings 'rows[0][1]' '{"type": "label", "text": "Hi"}' > /dev/null
changed | grep -q '"bind": "settings.sound" }, {"type": "label", "text": "Hi"} ],' ||
    die "insert: at a row's end, after a comma: $(changed)"
s insert settings 'rows[1]' '[ { "type": "label", "text": "Row" } ]' > /dev/null
grep -q '^    \[ { "type": "label", "text": "Row" } \],$' "$file" ||
    die "insert: a row, on a line of its own, indented as its neighbours: $(changed)"
s move settings 'rows[1]' 'rows[0]' > /dev/null
[ "$(s get settings 'rows[0][0].text')" = Row ] || die "move: a row to the top"
s remove settings 'rows[0]' > /dev/null
s remove settings 'rows[0][1]' > /dev/null
cmp -s "$work/original.json" "$file" || die "remove: back to the original's bytes: $(changed)"
ok "insert, move and remove: rows and widgets, each list's separator kept"

s move settings 'rows[3][0].rows[0][1]' 'rows[3][0].rows[0][0]' > /dev/null
[ "$(s get settings 'rows[3][0].rows[0][0].text')" = Loud ] &&
    [ "$(s get settings 'rows[3][0].rows[0][1].text')" = Mute ] || die "move: within a nested table's row"
grep -q '^        \[ { "type": "button", "text": "Loud", "tap": "set settings.volume 11.0" },$' "$file" ||
    die "move: the row's newline and indent kept: $(changed)"
! s move settings 'rows[3]' 'rows[3][0].rows[0]' 2> /dev/null || die "move: into itself"
! s insert settings 'rows[9]' '[]' 2> /dev/null || die "insert: past the end"
! s remove settings 'rows[1][0].max' 2> /dev/null || die "remove: a key (unset's)"
ok "move within a nested row; into itself, past the end and a key refused"

# A problem the file had moves with what has it: no new one, so the move is
# saved (its path changes, rows[1][0] to rows[0][0]); a new one still is not.
cp "$work/original.json" "$file"
s --force set settings 'rows[1][0].bind' nope.before > /dev/null 2>&1
s move settings 'rows[1]' 'rows[0]' > /dev/null 2> "$work/err.txt" ||
    die "move: refused for a problem the file had: $(cat "$work/err.txt")"
s get settings 'rows[0][0].bind' | grep -q nope.before || die "move: the row with its problem at the top"
! s set settings 'rows[2][0].bind' nope.again 2> /dev/null || die "set: a second problem of its kind saved"
ok "a problem the file had moves with its widget; a new one is still refused"

# An empty cell (squared's space): put in, read back, and refused a key it
# does not take.
cp "$work/original.json" "$file"
s insert settings 'rows[0][1]' '{"type": "space", "grow_x": true}' > /dev/null || die "insert: a space"
[ "$(s get settings 'rows[0][1].type')" = space ] || die "insert: the space read back"
! s set settings 'rows[0][1].text' x 2> /dev/null || die "set: a space takes no text"
ok "a space: an empty cell put in a row; a key it does not take refused"

# batch: several edits as one, checked once, one undo step.
cp "$work/original.json" "$file"
s batch settings '[["insert", "rows[1]", "[{\"type\": \"space\"}, {\"type\": \"space\"}]"], ["set", "rows[1][0]", "{\"type\": \"label\", \"text\": \"Both\"}"]]' > /dev/null ||
    die "batch: two edits"
[ "$(s get settings 'rows[1][0].text')" = Both ] && [ "$(s get settings 'rows[1][1].type')" = space ] ||
    die "batch: each edit on what the one before made"
s undo settings > /dev/null
cmp -s "$work/original.json" "$file" || die "batch: one undo takes it all back: $(changed)"
! s batch settings '[["insert", "rows[1]", "[]"], ["remove", "rows[99]"]]' 2> "$work/err.txt" &&
    grep -q 'edit 2 of the batch' "$work/err.txt" || die "batch: a bad edit names itself"
cmp -s "$work/original.json" "$file" || die "batch: refused, and nothing written: $(changed)"
! s batch settings '[["insert", "rows[0][0]", "{\"type\": \"label\", \"bind\": \"nope.x\"}"]]' 2> /dev/null ||
    die "batch: what the build would stop for is refused"
ok "batch: edits in turn, one undo step; a bad edit named, nothing written"

# new: a layout file from a shape, checked; undo takes it away.
layouts=$work/app/layouts
for made in "about screen empty" "menu screen list" "profile screen form" "tips pane empty" "share pane sheet"; do
    set -- $made
    s new "$1" "$2" "$3" > /dev/null || die "new: $made"
    [ -f "$layouts/$1.json" ] || die "new: $1.json made"
done
s check > /dev/null || die "new: every shape checks"
[ "$(s get share place)" = bottom ] && [ "$(s get tips kind)" = pane ] || die "new: a pane's keys"
[ "$(s get menu 'rows[3][0].text')" = Three ] || die "new: the list's buttons"
! s new about screen empty 2> /dev/null || die "new: a layout that is there"
! s new Bad screen empty 2> /dev/null || die "new: a name that is no C++ name"
! s new odd screen sheet 2> /dev/null || die "new: a sheet is a pane's"
! s new odd window empty 2> /dev/null || die "new: no such kind"
[ ! -e "$layouts/odd.json" ] || die "new: refused, no file"
s undo about > /dev/null
[ ! -e "$layouts/about.json" ] || die "new: undo takes the file away"
ok "new: each shape made and checked; refusals leave no file; undo removes it"

# landing: what squared_main pushes first, read and changed in its C++.
mkdir -p "$work/app/src"
printf 'void squared_main(sq::App& app)\n{\n    app.run<M>();\n    app.stage.push( layouts::landing );\n}\n' > "$work/app/src/main.cpp"
[ "$(s --json landing | grep -c '"landing": "landing"')" = 1 ] || die "landing: read from squared_main"
s landing settings > /dev/null || die "landing: set"
grep -q 'push( layouts::settings );' "$work/app/src/main.cpp" || die "landing: only the name changed: $(cat "$work/app/src/main.cpp")"
! s landing discard 2> /dev/null || die "landing: a pane refused"
! s landing nope 2> /dev/null || die "landing: no such layout"
grep -q 'layouts::settings' "$work/app/src/main.cpp" || die "landing: refused, the C++ as it was"
ok "landing: read from squared_main, the name changed in place; a pane refused"

# add: a built-in screen by name, in squared_main, its import and names.json.
printf '// the app\nimport squared;\n\nvoid squared_main(sq::App& app)\n{\n    app.run<M>();\n    app.stage.push( layouts::settings );\n}\n' > "$work/app/src/main.cpp"
! s add settings 2> "$work/err.txt" && grep -q 'a layout is named settings' "$work/err.txt" ||
    die "add: refused beside a layout of its name: $(cat "$work/err.txt")"
mv "$layouts/settings.json" "$work/settings.json"
printf 'app = {
  name = "test",
}
' > "$work/build.lua"
s landing landing > /dev/null
s add settings > /dev/null || die "add settings"
grep -q '^    sq::start_settings(app.stage, "test");$' "$work/app/src/main.cpp" || die "add: the line: $(cat "$work/app/src/main.cpp")"
[ "$(cat "$work/sq_app/assets/settings.json")" = '{"cards": []}' ] || die "add: settings.json"
printf '{"cards": [{"title": "Mine", "entries": []}]}\n' > "$work/sq_app/assets/settings.json"
grep -q '^import sq.settings;$' "$work/app/src/main.cpp" || die "add: the import: $(cat "$work/app/src/main.cpp")"
[ "$(s get landing 'rows[0][0].type' 2>/dev/null || true)" != "" ] || true
grep -q '^  libraries = {"settings"},$' "$work/build.lua" || die "add: build.lua's libraries: $(cat "$work/build.lua")"
grep -q '"settings"' "$work/app/names.json" || die "add: names.json's screens: $(cat "$work/app/names.json")"
! s add settings 2> /dev/null || die "add: twice"
! s add nope 2> /dev/null || die "add: no such built-in"
s new sure pane confirm > /dev/null || die "new: confirm"
[ "$(s get sure 'rows[1][1].text')" = Yes ] || die "new: confirm's Yes"
! s new sure2 screen confirm 2> /dev/null || die "new: a confirm is a pane's"
s check > /dev/null || die "add: everything checks"
# build.lua's app on one line, as a template writes it: the field inside its braces.
cp "$work/app/src/main.cpp" "$work/app/names.json" "$work/"
printf '// the app\nimport squared;\n\nvoid squared_main(sq::App& app)\n{\n    app.stage.push( layouts::landing );\n}\n' > "$work/app/src/main.cpp"
printf 'app = {name = "test", package = "a.b"} -- {x}\ninclude("t.lua")\n' > "$work/build.lua"
s add settings > /dev/null || die "add settings: one line"
[ "$(head -n 1 "$work/build.lua")" = 'app = {name = "test", package = "a.b", libraries = {"settings"}} -- {x}' ] ||
    die "add: one line's libraries: $(cat "$work/build.lua")"
grep -q 'sq::start_settings(app.stage, "a.b");' "$work/app/src/main.cpp" || die "add: the package's id: $(cat "$work/app/src/main.cpp")"
grep -q '"Mine"' "$work/sq_app/assets/settings.json" || die "add: an app's settings.json kept"
rm -r "$work/sq_app"
mv "$work/main.cpp" "$work/app/src/main.cpp"; mv "$work/names.json" "$work/app/names.json"
mv "$work/settings.json" "$layouts/settings.json"
ok "add: a built-in in squared_main, its import, names.json; confirm, a pane's shape"

# rename: the file, every tap going to it, and the landing's push.
cp "$work/original.json" "$file"
printf 'void squared_main(sq::App& app)\n{\n    app.stage.push(layouts::landing);\n}\n' > "$work/app/src/main.cpp"
before=1 # settings.json's Discard button
s rename discard toss > /dev/null || die "rename: discard to toss"
[ -f "$layouts/toss.json" ] && [ ! -e "$layouts/discard.json" ] || die "rename: the file"
[ "$(cat "$layouts"/*.json | grep -c '"open toss"')" = "$before" ] || die "rename: every tap: $(grep -h tap "$layouts"/*.json)"
! grep -q '"open discard"' "$layouts"/*.json || die "rename: no tap left to the old name"
s check > /dev/null || die "rename: everything checks"
s rename landing start > /dev/null || die "rename: the landing"
grep -q 'push(layouts::start)' "$work/app/src/main.cpp" || die "rename: the landing's push: $(cat "$work/app/src/main.cpp")"
! s rename start settings 2> /dev/null || die "rename: onto a layout"
! s rename nope other 2> /dev/null || die "rename: no such layout"
! s rename start Bad 2> /dev/null || die "rename: not a C++ name"
s rename start landing > /dev/null && s rename toss discard > /dev/null || die "rename: back"
ok "rename: the file, its taps, the landing's push; onto a layout refused"

# The workspace's shape: sq/layouts and sq/names.json beside sq_app, found
# from --app as the older shape's app/layouts are.
shaped=$work/shaped
mkdir -p "$shaped/sq_app" "$shaped/sq"
cp -r "$layouts" "$shaped/sq/layouts"
[ -f "$work/app/names.json" ] && cp "$work/app/names.json" "$shaped/sq/names.json"
"$sqgui" --app "$shaped/sq_app" list > "$work/shaped.txt" || die "shape: list"
grep -q landing "$work/shaped.txt" || die "shape: sq/layouts read: $(cat "$work/shaped.txt")"
"$sqgui" --app "$shaped/sq_app" set landing 'rows[0][0].text' Shaped > /dev/null || die "shape: set"
grep -q Shaped "$shaped/sq/layouts/landing.json" || die "shape: written in sq/layouts"
# squared_main in sq_app/src, as the Android template writes it: add and
# landing find it there, not in sq/src.
mkdir -p "$shaped/sq_app/src"
printf '// the app\nimport squared;\n\nvoid squared_main(sq::App& app)\n{\n    app.stage.push(layouts::landing);\n}\n' > "$shaped/sq_app/src/main.cpp"
printf 'app = {name = "shaped", package = "a.shaped"}\ninclude("sq/build/template.lua")\n' > "$shaped/build.lua"
"$sqgui" --app "$shaped/sq_app" landing | grep -q "^landing .*sq_app/src/main.cpp" || die "shape: landing read from sq_app/src"
rm -f "$shaped/sq/layouts/settings.json" # the fixture's own: add refuses beside it
"$sqgui" --app "$shaped/sq_app" add settings > /dev/null 2> "$work/err.txt" || die "shape: add settings: $(cat "$work/err.txt")"
grep -q 'sq::start_settings(app.stage, "a.shaped");' "$shaped/sq_app/src/main.cpp" || die "shape: add's line: $(cat "$shaped/sq_app/src/main.cpp")"
[ -f "$shaped/sq_app/assets/settings.json" ] || die "shape: add's settings.json"
grep -q '"settings"' "$shaped/sq/names.json" || die "shape: names.json's screens: $(cat "$shaped/sq/names.json")"
ok "shape: sq/layouts and sq/names.json beside sq_app; squared_main in sq_app/src"

# The editor's commands (sqgui.structure), as sqIDE's buttons run them: each
# one undo step, back to the file's bytes; a refusal says why and saves nothing.
file=$shaped/sq/layouts/landing.json
e() { "$sqgui" --app "$shaped/sq_app" "$@"; }
cp "$file" "$work/landing.json"
e duplicate landing 'rows[0][0]' > /dev/null
[ "$(e get landing 'rows[0][1].text')" = Shaped ] || die "duplicate"
e nudge landing 'rows[0][1]' down > /dev/null
[ "$(e get landing 'rows[1][0].text')" = Shaped ] || die "nudge: a row of its own"
e size landing 'rows[1][0]' width grow > /dev/null
[ "$(e get landing 'rows[1][0].grow_x')" = true ] || die "size"
e wrap landing 'rows[1][0]' flow > /dev/null
[ "$(e get landing 'rows[1][0].nodes[0].text')" = Shaped ] || die "wrap"
e unwrap landing 'rows[1][0]' > /dev/null
[ "$(e get landing 'rows[1][0].text')" = Shaped ] || die "unwrap"
e column landing 'rows[1][0]' add > /dev/null
[ "$(e get landing 'rows[1][1].type')" = space ] || die "column add"
e column landing 'rows[1][1]' remove > /dev/null
! e get landing 'rows[1][1].type' > /dev/null 2>&1 || die "column remove"
! e nudge landing 'rows[0][0]' up 2> "$work/err.txt" && grep -q 'at the top' "$work/err.txt" || die "nudge: refused"
! e nudge landing 'rows[0][0]' sideways 2> /dev/null || die "nudge: a direction"
for _ in 1 2 3 4 5 6 7; do e undo landing > /dev/null || die "structure: undo"; done
cmp -s "$work/landing.json" "$file" || die "structure: back to the bytes: $(diff "$work/landing.json" "$file")"
ok "duplicate, nudge, size, wrap, unwrap, column: one undo step each"
