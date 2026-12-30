// sqgui: the squared SDK's UI editor. It reads an app's layouts and
// names.json and says what they hold, as words or as JSON (--json) (phase 2,
// the viewer), and changes one thing at a time, keeping every other byte of
// the file (phase 3: set, unset, undo; 0.4: insert, remove, move).
//
//   sqgui list                       every layout: its kind, its nodes, whether it checks
//   sqgui show LAYOUT                its nodes as an outline, each with its path
//   sqgui get LAYOUT PATH            one value: sqgui get settings rows[1][0].bind
//   sqgui check                      every problem the build would stop for, and
//                                    what squared's audit finds at a phone's,
//                                    a phone on its side's and a tablet's size
//                                    (exit 1)
//   sqgui map                        which layout pushes, replaces, opens or closes which
//   sqgui names                      names.json's addresses, and the layouts using each
//   sqgui view                       the terminal face: the layouts in character cells
//   sqgui set LAYOUT PATH VALUE      change a value, or add a key: sqgui set settings rows[1][0].max 20
//   sqgui unset LAYOUT PATH          remove a key
//   sqgui insert LAYOUT PATH VALUE   put a widget or row into a list, at PATH's index
//   sqgui remove LAYOUT PATH         take a widget or row out of its list
//   sqgui move LAYOUT FROM TO        the widget or row at FROM, to be at TO
//   sqgui duplicate LAYOUT PATH, nudge LAYOUT PATH left|right|up|down,
//   sqgui wrap LAYOUT PATH table|flow|scroll|stack, unwrap LAYOUT PATH,
//   sqgui column LAYOUT PATH add|remove, size LAYOUT PATH AXIS own|fill|grow
//                                    the editor's commands (sqgui.structure)
//   sqgui undo LAYOUT                the file as it was before sqgui's last edit
//   sqgui batch LAYOUT EDITS         several edits as one: checked once, saved
//                                    once, one step for undo
//
//   --app DIR      the app's folder: DIR/names.json and DIR/layouts/
//   --names FILE   names.json, and --layouts DIR the layout folder, one by one
//   --json         the answer as JSON
//
// Where the files are: --app, --names and --layouts, else square's answer for
// this workspace (`square --json info`: its app and layouts roles). sqgui
// never looks for them itself (the design: "it asks square").

#include <stdio.h> // popen, stderr, stdout: macros import std does not bring

import sq.data;
import sq.graphics;
import sq.gui;
import sq.messaging;
import sqgui.reading;
import sqgui.app;
import sqgui.face;
import sqgui.edit;
import sqgui.structure;
import std;

namespace {

namespace fs = std::filesystem;
using sq::data::JsonValue;
using namespace sqgui;

int usage(std::FILE *out = stderr, int status = 2) {
  std::println(
      out,
      "usage: sqgui [--app DIR | --names FILE --layouts DIR] [--json] COMMAND\n"
      "  list                every layout: its kind, its nodes, whether it "
      "checks\n"
      "  show LAYOUT         its nodes as an outline, each with its path\n"
      "  get LAYOUT PATH     one value (sqgui get settings rows[1][0].bind)\n"
      "  check               every problem the build would stop for, and the\n"
      "                      accessibility audit's at three sizes\n"
      "  map                 which layout pushes, replaces, opens or closes "
      "which\n"
      "  names               names.json's addresses, and the layouts using "
      "each\n"
      "  view                the terminal face: browse the layouts, drawn in "
      "cells\n"
      "  set LAYOUT PATH VALUE   change one value, or add a key (VALUE: JSON, "
      "else text)\n"
      "  unset LAYOUT PATH   remove a key\n"
      "  insert LAYOUT PATH VALUE   put a widget or row into a list: before\n"
      "                      PATH's index, or at the end (index = length)\n"
      "  remove LAYOUT PATH  take a widget or row out of its list\n"
      "  move LAYOUT FROM TO the widget or row at FROM, to be at TO\n"
      "  duplicate LAYOUT PATH   the widget or row again, after it\n"
      "  nudge LAYOUT PATH left|right|up|down   one step: past its neighbour,\n"
      "                      into a row of its own, or into the next row\n"
      "  wrap LAYOUT PATH table|flow|scroll|stack   the widget (or a row's\n"
      "                      widgets) in a container, in its cell\n"
      "  unwrap LAYOUT PATH  a container's content in its place\n"
      "  column LAYOUT PATH add|remove   an empty column after the cell's, or\n"
      "                      the cell's column out of every row\n"
      "  size LAYOUT PATH width|height own|fill|grow   how it takes its cell\n"
      "  undo LAYOUT         put back the file as it was before sqgui's last "
      "edit\n"
      "  batch LAYOUT EDITS  several edits as one (one check, one undo step):\n"
      "                      [[\"insert\", PATH, VALUE], [\"remove\", PATH], ...],\n"
      "                      each as its command's words, in turn\n"
      "  new LAYOUT KIND SHAPE   a new layout file: KIND screen or pane, SHAPE\n"
      "                      empty, list, form; or sheet (at the bottom) or\n"
      "                      confirm (a question, No and Yes), a pane's;\n"
      "                      undo takes it away\n"
      "  landing [LAYOUT]    the screen squared_main pushes first (its C++, in\n"
      "                      src/); with LAYOUT, that screen pushed instead\n"
      "  add BUILTIN         one of squared's screens added by name (settings):\n"
      "                      its line in squared_main (settings:\n"
      "                      sq::start_settings, app.package's preferences),\n"
      "                      its import, names.json's screens (so a tap can\n"
      "                      push it), build.lua's app.libraries, and for\n"
      "                      settings sq_app/assets/settings.json, its cards\n"
      "  rename OLD NEW      a layout renamed: its file, every tap going to it,\n"
      "                      and squared_main's push when it is the landing\n"
      "  --force             save an edit the build would stop for\n"
      "where the files are: --app, --names, --layouts, else square's answer");
  return status;
}

// --- the commands -----------------------------------------------------------

int list(const App &app, bool as_json) {
  JsonValue::Array rows;
  for (const sqgui::Read &one : app.layouts) {
    const sqgui::Compiled *compiled = find_compiled(app, one.layout.name);
    const std::size_t problems = problems_in(app, one.layout.name);
    const std::size_t nodes = compiled != nullptr ? compiled->nodes.size()
                                                  : nodes_of(one.root).size();
    if (as_json) {
      rows.emplace_back(JsonValue::Object{
          {"name", JsonValue(one.layout.name)},
          {"kind", JsonValue(kind_word(one.layout.kind))},
          {"nodes", JsonValue(static_cast<std::int64_t>(nodes))},
          {"problems", JsonValue(static_cast<std::int64_t>(problems))},
      });
    } else {
      std::println("{:<20} {:<7} {:>4} nodes{}", one.layout.name,
                   kind_word(one.layout.kind), nodes,
                   problems == 0 ? std::string()
                                 : std::format("  {} problem{}", problems,
                                               problems == 1 ? "" : "s"));
    }
  }
  if (as_json) {
    std::println("{}", json_text(JsonValue(std::move(rows)), true));
  } else if (app.layouts.empty()) {
    std::println("no layouts{}",
                 app.files.layouts.empty() ? "" : " in " + app.files.layouts);
  }
  return 0;
}

int show(const App &app, std::string_view name, bool as_json) {
  const sqgui::Read *layout = find_layout(app, name);
  if (layout == nullptr) {
    std::println(stderr, "sqgui: no layout {} (sqgui list)", name);
    return 1;
  }
  const std::vector<Visit> visits = nodes_of(layout->root);
  if (as_json) {
    JsonValue::Array nodes;
    for (const Visit &v : visits) {
      nodes.emplace_back(JsonValue::Object{
          {"path", JsonValue(v.path)},
          {"depth", JsonValue(static_cast<std::int64_t>(v.depth))},
          {"node", *v.node}});
    }
    std::println(
        "{}", json_text(JsonValue(JsonValue::Object{
                            {"name", JsonValue(layout->layout.name)},
                            {"kind", JsonValue(kind_word(layout->layout.kind))},
                            {"nodes", JsonValue(std::move(nodes))}}),
                        true));
    return 0;
  }
  std::string head = std::format("{} ({}", layout->layout.name,
                                 kind_word(layout->layout.kind));
  if (const JsonValue *place = layout->root.find("place")) {
    head += ", " + text_of(place);
  }
  if (const JsonValue *modal = layout->root.find("modal");
      modal != nullptr && modal->boolean_if() != nullptr &&
      *modal->boolean_if()) {
    head += ", modal";
  }
  std::println("{})", head);
  if (const std::string note = text_of(layout->root.find("note"));
      !note.empty()) {
    std::println("  {}", note);
  }
  for (const Visit &v : visits) {
    std::println("{}{:<{}}  {}",
                 std::string(static_cast<std::size_t>(2 + 2 * v.depth), ' '),
                 v.path, std::max(0, 24 - 2 * v.depth), node_words(*v.node));
  }
  if (const std::size_t problems = problems_in(app, name); problems != 0) {
    std::println("  {} problem{}: sqgui check", problems,
                 problems == 1 ? "" : "s");
  }
  return 0;
}

int get(const App &app, std::string_view name, std::string_view path,
        bool as_json) {
  const sqgui::Read *layout = find_layout(app, name);
  if (layout == nullptr) {
    std::println(stderr, "sqgui: no layout {} (sqgui list)", name);
    return 1;
  }
  const auto value = at_path(layout->root, path);
  if (!value) {
    std::println(stderr, "sqgui: {}.json: {}", name, value.error());
    return 1;
  }
  const std::string *s = (*value)->string_if();
  std::println("{}",
               s != nullptr && !as_json
                   ? *s
                   : json_text(**value, (*value)->object_if() != nullptr));
  return 0;
}

namespace {

/// Text measured as a monospace font of squared's size would be: enough for
/// laying out, where what the audit asks is sizes against the touch's 48.
class Measure final : public sq::gui::Painter {
public:
  [[nodiscard]] sq::gui::Size measure_text(std::string_view text) override {
    return {static_cast<float>(text.size()) * 9.0F, 18.0F};
  }
  void fill_rectangle(const sq::gui::Rectangle &, sq::graphics::Color) override {}
  void stroke_rectangle(const sq::gui::Rectangle &, sq::graphics::Color,
                        float) override {}
  void draw_region(const sq::graphics::TextureRegion &, const sq::gui::Rectangle &,
                   sq::graphics::Color) override {}
  void draw_text(std::string_view, float, float, sq::graphics::Color) override {}
  void push_clip(const sq::gui::Rectangle &) override {}
  void pop_clip() override {}
};

/// A size the audit lays a layout out at: its name, the screen in squared's
/// units (720 the shorter side), and its classes, from a device's dp.
struct Size {
  std::string_view name;
  sq::gui::Size screen;
  sq::gui::LayoutClass classes;
};

/// A phone held upright (411 by 731 dp), on its side, and a tablet (1280 by 800).
const std::array<Size, 3> sizes{{
    {"phone", {720.0F, 1280.0F}, sq::gui::layout_class_for(411.0F, 731.0F)},
    {"phone on its side", {1280.0F, 720.0F}, sq::gui::layout_class_for(731.0F, 411.0F)},
    {"tablet", {1152.0F, 720.0F}, sq::gui::layout_class_for(1280.0F, 800.0F)},
}};

/// squared's audit (sq::gui::audit_layout) of every layout that checked, at
/// each size, in squared's own skin: what is under a touch's size, and an
/// exit out of a thumb's reach. A finding at several sizes is said once a size.
[[nodiscard]] sq::gui::FileProblems audit_problems(const App &app) {
  sq::gui::FileProblems out;
  Measure painter;
  const sq::gui::Skin skin;
  for (const sqgui::Compiled &one : app.compiled) {
    const sq::gui::Layout layout(one.name, one.kind, one.nodes, one.text, one.numbers,
                                 one.pane, one.extras, one.rules);
    for (const Size &size : sizes) {
      for (const sq::gui::AuditFinding &found :
           sq::gui::audit_layout(layout, skin, painter, size.screen, size.classes)) {
        sq::gui::FileProblem problem;
        problem.where = one.name + ".json (" + std::string(size.name) + ")";
        problem.what = found.what;
        out.push_back(std::move(problem));
      }
    }
  }
  return out;
}

} // namespace

int check(const App &read, bool as_json) {
  // The build's problems, then the audit's.
  App app = read;
  for (sq::gui::FileProblem &p : audit_problems(read)) {
    app.problems.push_back(std::move(p));
  }
  if (as_json) {
    JsonValue::Array problems;
    for (const sq::gui::FileProblem &p : app.problems) {
      problems.emplace_back(JsonValue::Object{{"where", JsonValue(p.where)},
                                              {"what", JsonValue(p.what)}});
    }
    std::println("{}",
                 json_text(JsonValue(JsonValue::Object{
                               {"names", JsonValue(static_cast<std::int64_t>(
                                             app.schema.names.size()))},
                               {"layouts", JsonValue(static_cast<std::int64_t>(
                                               app.layouts.size()))},
                               {"problems", JsonValue(std::move(problems))}}),
                           true));
  } else {
    for (const sq::gui::FileProblem &p : app.problems) {
      std::println("{}: {}", p.where, p.what);
    }
    if (app.problems.empty()) {
      std::println("no problems: {} name{}, {} layout{}",
                   app.schema.names.size(),
                   app.schema.names.size() == 1 ? "" : "s", app.layouts.size(),
                   app.layouts.size() == 1 ? "" : "s");
    } else {
      std::println("{} problem{}", app.problems.size(),
                   app.problems.size() == 1 ? "" : "s");
    }
  }
  return app.problems.empty() ? 0 : 1;
}

int map(const App &app, bool as_json) {
  const std::vector<Edge> edges = edges_of(app);
  if (as_json) {
    JsonValue::Array nodes;
    for (const sqgui::Read &one : app.layouts) {
      nodes.emplace_back(
          JsonValue::Object{{"name", JsonValue(one.layout.name)},
                            {"kind", JsonValue(kind_word(one.layout.kind))},
                            {"cpp", JsonValue(false)}});
    }
    for (const std::string &screen : app.schema.screens) {
      nodes.emplace_back(JsonValue::Object{{"name", JsonValue(screen)},
                                           {"kind", JsonValue("screen")},
                                           {"cpp", JsonValue(true)}});
    }
    JsonValue::Array links;
    for (const Edge &e : edges) {
      if (e.verb == "do" || e.verb == "set") {
        continue;
      }
      links.emplace_back(JsonValue::Object{
          {"from", JsonValue(e.from)},
          {"verb", JsonValue(e.verb)},
          {"to", e.target.empty() ? JsonValue(nullptr) : JsonValue(e.target)},
          {"path", JsonValue(e.path)}});
    }
    std::println("{}", json_text(JsonValue(JsonValue::Object{
                                     {"layouts", JsonValue(std::move(nodes))},
                                     {"links", JsonValue(std::move(links))}}),
                                 true));
    return 0;
  }
  for (const sqgui::Read &one : app.layouts) {
    std::println("{} ({})", one.layout.name, kind_word(one.layout.kind));
    bool any = false;
    for (const Edge &e : edges) {
      if (e.from != one.layout.name || e.verb == "do" || e.verb == "set") {
        continue;
      }
      any = true;
      if (navigates(e.verb)) {
        const bool cpp = find_layout(app, e.target) == nullptr &&
                         app.schema.has_screen(e.target);
        std::println("  {:<8} {}{}", e.verb, e.target, cpp ? "  (C++)" : "");
      } else {
        std::println("  {}", e.verb);
      }
    }
    if (!any) {
      std::println("  (goes nowhere)");
    }
  }
  for (const std::string &screen : app.schema.screens) {
    std::println("{} (screen, C++)", screen);
  }
  return 0;
}

int names(const App &app, bool as_json) {
  // Which layouts bind or tap each address.
  std::map<std::string, std::set<std::string>> users;
  for (const sqgui::Read &one : app.layouts) {
    for (const Visit &v : nodes_of(one.root)) {
      if (const std::string bind = text_of(v.node->find("bind"));
          !bind.empty()) {
        users[bind].insert(one.layout.name);
      }
      const std::string tap = text_of(v.node->find("tap"));
      if (tap.starts_with("do ") || tap.starts_with("set ")) {
        std::string rest = tap.substr(tap.find(' ') + 1);
        users[rest.substr(0, rest.find(' '))].insert(one.layout.name);
      }
    }
  }
  JsonValue::Array rows;
  for (const sq::gui::NameEntry &entry : app.schema.names) {
    std::string verbs;
    for (const auto &[verb, word] :
         {std::pair{sq::messaging::Verb::state, "state"},
          std::pair{sq::messaging::Verb::set, "set"},
          std::pair{sq::messaging::Verb::do_, "do"},
          std::pair{sq::messaging::Verb::event, "event"}}) {
      if (entry.verbs.has(verb)) {
        verbs += (verbs.empty() ? "" : ",") + std::string(word);
      }
    }
    std::string used;
    for (const std::string &u : users[entry.name]) {
      used += (used.empty() ? "" : ", ") + u;
    }
    const std::string type(entry.list.empty() ? type_word(entry.type) : "list");
    if (as_json) {
      JsonValue::Array by;
      for (const std::string &u : users[entry.name]) {
        by.emplace_back(u);
      }
      rows.emplace_back(
          JsonValue::Object{{"name", JsonValue(entry.name)},
                            {"type", JsonValue(type)},
                            {"verbs", JsonValue(verbs)},
                            {"uid", JsonValue(entry.uid)},
                            {"note", JsonValue(entry.note)},
                            {"used_by", JsonValue(std::move(by))}});
    } else {
      std::println("{:<24} {:<6} {:<12} {:<3}  {}", entry.name, type, verbs,
                   entry.uid ? "uid" : "", used.empty() ? "(unused)" : used);
    }
  }
  if (as_json) {
    std::println("{}", json_text(JsonValue(std::move(rows)), true));
  } else if (app.schema.names.empty()) {
    std::println("no names{}",
                 app.files.names.empty() ? " (no names.json)" : "");
  }
  return 0;
}

// --- the editing commands (phase 3) -----------------------------------------
//
// An edit rewrites only the value it touches (sqgui.edit); the rest of the
// file keeps its bytes. The result is checked as the build would check it:
// an edit that gives the layout a problem it did not have is not saved
// (--force saves it all the same). Each save keeps the file as it was, for
// `sqgui undo`, in $XDG_STATE_HOME/sqgui/undo (else ~/.local/state/sqgui/undo),
// never in the workspace.

[[nodiscard]] std::optional<std::string> read_text(const fs::path &path) {
  std::ifstream in(path, std::ios::binary);
  if (!in) {
    return std::nullopt;
  }
  return std::string(std::istreambuf_iterator<char>(in),
                     std::istreambuf_iterator<char>());
}

/// `text` written to `path` whole: to a file beside it, then renamed over it.
[[nodiscard]] bool write_text(const fs::path &path, std::string_view text) {
  const fs::path temporary = path.string() + ".sqgui-new";
  {
    std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
    if (!out ||
        !out.write(text.data(), static_cast<std::streamsize>(text.size()))) {
      return false;
    }
  }
  std::error_code error;
  fs::rename(temporary, path, error);
  if (error) {
    fs::remove(temporary, error);
    return false;
  }
  return true;
}

/// Where a layout file's undo steps are kept.
[[nodiscard]] fs::path undo_folder(const fs::path &file) {
  const char *state = std::getenv("XDG_STATE_HOME");
  const char *home = std::getenv("HOME");
  fs::path base = state != nullptr && *state != '\0' ? fs::path(state)
                  : home != nullptr ? fs::path(home) / ".local/state"
                                    : fs::path(".");
  std::error_code error;
  std::string key = fs::absolute(file, error).lexically_normal().string();
  std::ranges::replace(key, '/', '%');
  return base / "sqgui" / "undo" / key;
}

/// The undo steps kept for a file, oldest first (each NNNN.before and
/// NNNN.after).
[[nodiscard]] std::vector<int> undo_steps(const fs::path &folder) {
  std::vector<int> steps;
  std::error_code error;
  for (const fs::directory_entry &entry :
       fs::directory_iterator(folder, error)) {
    if (entry.path().extension() == ".before") {
      int n = 0;
      const std::string stem = entry.path().stem().string();
      if (std::from_chars(stem.data(), stem.data() + stem.size(), n).ec ==
          std::errc()) {
        steps.push_back(n);
      }
    }
  }
  std::ranges::sort(steps);
  return steps;
}

constexpr std::size_t undo_kept = 50;

void keep_undo(const fs::path &file, std::string_view before,
               std::string_view after) {
  const fs::path folder = undo_folder(file);
  std::error_code error;
  fs::create_directories(folder, error);
  std::vector<int> steps = undo_steps(folder);
  const int next = steps.empty() ? 1 : steps.back() + 1;
  const auto name = [&](int n, std::string_view ext) {
    return folder / std::format("{:04}.{}", n, ext);
  };
  if (!write_text(name(next, "before"), before) ||
      !write_text(name(next, "after"), after)) {
    std::println(stderr,
                 "sqgui: saved, but could not keep the step for undo in {}",
                 folder.string());
    return;
  }
  while (steps.size() + 1 > undo_kept) {
    fs::remove(name(steps.front(), "before"), error);
    fs::remove(name(steps.front(), "after"), error);
    steps.erase(steps.begin());
  }
}

/// VALUE as JSON: as typed when it is JSON (11, true, "11", {...}), else a
/// string.
[[nodiscard]] std::string value_json(std::string_view typed) {
  if (sq::data::parse_json(typed).has_value()) {
    return std::string(typed);
  }
  return sqgui::json_string(typed);
}

/// One of a layout's problems: its "where: what" line, and the what alone.
struct Problem {
  std::string line;
  std::string what;
};

/// The problems a layout has.
[[nodiscard]] std::vector<Problem> problems_of(const App &app,
                                               std::string_view name) {
  const std::string file = std::string(name) + ".json";
  std::vector<Problem> out;
  for (const sq::gui::FileProblem &p : app.problems) {
    if (p.where == file || p.where.starts_with(file + ":")) {
      out.push_back({std::format("{}: {}", p.where, p.what), p.what});
    }
  }
  return out;
}

/// The problems in `has` that `had` did not have, by what is wrong, not
/// where: a move takes a problem the file had with what it moves (its path
/// changes, rows[0][2].tap to rows[0][0].tap), and that is no new one. As
/// many of each as there are more of than before.
[[nodiscard]] std::vector<std::string>
added_problems(const std::vector<Problem> &had,
               const std::vector<Problem> &has) {
  std::map<std::string, std::size_t> before;
  for (const Problem &p : had) {
    ++before[p.what];
  }
  std::vector<std::string> added;
  for (const Problem &p : has) {
    if (auto found = before.find(p.what);
        found != before.end() && found->second > 0) {
      --found->second;
    } else {
      added.push_back(p.line);
    }
  }
  return added;
}

/// Write `after` over the layout's file, check it, and keep it or put back
/// `before`. `what` says what was done, for the words and --json.
int save_edit(const App &app, std::string_view name, const fs::path &file,
              const std::string &before, const std::string &after,
              std::string_view what, bool force, bool as_json,
              bool keep_step = true) {
  if (after == before) {
    std::println("{}", as_json ? R"({"changed": false})" : "no change");
    return 0;
  }
  const std::vector<Problem> had = problems_of(app, name);
  if (!write_text(file, after)) {
    std::println(stderr, "sqgui: {} could not be written", file.string());
    return 1;
  }
  const App now = read_app(app.files);
  const std::vector<Problem> has = problems_of(now, name);
  const std::vector<std::string> added = added_problems(had, has);
  if (!added.empty() && !force) {
    std::error_code error;
    // An empty `before`: there was no file (sqgui new).
    if (before.empty() ? !fs::remove(file, error) : !write_text(file, before)) {
      std::println(stderr, "sqgui: {} could not be put back; it holds the edit",
                   file.string());
    }
    for (const std::string &p : added) {
      std::println(stderr, "{}", p);
    }
    std::println(stderr,
                 "sqgui: not saved: the build would stop for {} (--force saves "
                 "it anyway)",
                 added.size() == 1 ? "this" : "these");
    return 1;
  }
  if (keep_step) {
    keep_undo(file, before, after);
  }
  if (as_json) {
    JsonValue::Array problems;
    for (const Problem &p : has) {
      problems.emplace_back(p.line);
    }
    std::println("{}",
                 json_text(JsonValue(JsonValue::Object{
                               {"changed", JsonValue(true)},
                               {"layout", JsonValue(std::string(name))},
                               {"did", JsonValue(std::string(what))},
                               {"problems", JsonValue(std::move(problems))}}),
                           true));
  } else {
    std::println("{}.json: {}", name, what);
    for (const std::string &p : added) {
      std::println("{}", p);
    }
  }
  return 0;
}

/// The layout's file, or why not.
[[nodiscard]] std::optional<fs::path> layout_file(const App &app,
                                                  std::string_view name) {
  if (find_layout(app, name) == nullptr || app.files.layouts.empty()) {
    std::println(stderr, "sqgui: no layout {} (sqgui list)", name);
    return std::nullopt;
  }
  return fs::path(app.files.layouts) / (std::string(name) + ".json");
}

int set(const App &app, std::string_view name, std::string_view path,
        std::string_view typed, bool force, bool as_json) {
  const auto file = layout_file(app, name);
  const auto steps = sqgui::parse_path(path);
  if (!file) {
    return 1;
  }
  if (!steps) {
    std::println(stderr, "sqgui: {} is not a path (rows[1][0].text)", path);
    return 2;
  }
  const auto before = read_text(*file);
  if (!before) {
    std::println(stderr, "sqgui: {} could not be read", file->string());
    return 1;
  }
  const std::string value = value_json(typed);
  const auto after = sqgui::set_value(*before, *steps, value);
  if (!after) {
    std::println(stderr, "sqgui: {}.json: {}", name, after.error());
    return 1;
  }
  return save_edit(app, name, *file, *before, *after,
                   std::format("{} = {}", path, value), force, as_json);
}

int unset(const App &app, std::string_view name, std::string_view path,
          bool force, bool as_json) {
  const auto file = layout_file(app, name);
  const auto steps = sqgui::parse_path(path);
  if (!file) {
    return 1;
  }
  if (!steps) {
    std::println(stderr, "sqgui: {} is not a path (rows[1][0].style)", path);
    return 2;
  }
  const auto before = read_text(*file);
  if (!before) {
    std::println(stderr, "sqgui: {} could not be read", file->string());
    return 1;
  }
  const auto after = sqgui::unset_value(*before, *steps);
  if (!after) {
    std::println(stderr, "sqgui: {}.json: {}", name, after.error());
    return 1;
  }
  return save_edit(app, name, *file, *before, *after,
                   std::format("{} removed", path), force, as_json);
}

/// One edit to a layout's file: `change` turns its text into the new text.
int edit_layout(const App &app, std::string_view name, std::string_view what,
                bool force, bool as_json,
                const std::function<std::expected<std::string, std::string>(
                    std::string_view)> &change) {
  const auto file = layout_file(app, name);
  if (!file) {
    return 1;
  }
  const auto before = read_text(*file);
  if (!before) {
    std::println(stderr, "sqgui: {} could not be read", file->string());
    return 1;
  }
  const auto after = change(*before);
  if (!after) {
    std::println(stderr, "sqgui: {}.json: {}", name, after.error());
    return 1;
  }
  return save_edit(app, name, *file, *before, *after, what, force, as_json);
}

/// PATH as steps, or nothing (said).
[[nodiscard]] std::optional<std::vector<sqgui::Step>>
path_of(std::string_view path) {
  auto steps = sqgui::parse_path(path);
  if (!steps) {
    std::println(stderr, "sqgui: {} is not a path (rows[1][0])", path);
  }
  return steps;
}

int insert(const App &app, std::string_view name, std::string_view path,
           std::string_view typed, bool force, bool as_json) {
  const auto steps = path_of(path);
  if (!steps) {
    return 2;
  }
  const std::string value = value_json(typed);
  return edit_layout(app, name, std::format("{} inserted", path), force,
                     as_json, [&](std::string_view text) {
                       return sqgui::insert_value(text, *steps, value);
                     });
}

int remove(const App &app, std::string_view name, std::string_view path,
           bool force, bool as_json) {
  const auto steps = path_of(path);
  if (!steps) {
    return 2;
  }
  return edit_layout(
      app, name, std::format("{} removed", path), force, as_json,
      [&](std::string_view text) { return sqgui::remove_value(text, *steps); });
}

int move(const App &app, std::string_view name, std::string_view from,
         std::string_view to, bool force, bool as_json) {
  const auto a = path_of(from);
  const auto b = path_of(to);
  if (!a || !b) {
    return 2;
  }
  return edit_layout(
      app, name, std::format("{} moved to {}", from, to), force, as_json,
      [&](std::string_view text) { return sqgui::move_value(text, *a, *b); });
}

/// The editor's commands (sqgui.structure), as sqIDE's buttons run them:
/// `words` the command's own, the layout's name among them.
int structure(const App &app, const std::vector<std::string_view> &words,
              bool force, bool as_json) {
  const std::string_view command = words[0];
  const std::string_view path = words[2];
  if (!path_of(path)) {
    return 2;
  }
  /// Which of `names` the word is; nothing, said, for another.
  const auto one_of = [&](std::string_view word,
                          std::initializer_list<std::string_view> names)
      -> std::optional<std::size_t> {
    const auto found = std::ranges::find(names, word);
    if (found == names.end()) {
      std::string list;
      for (const std::string_view name : names) {
        list += (list.empty() ? "" : ", ") + std::string(name);
      }
      std::println(stderr, "sqgui: {}: {}, not {}", command, list, word);
      return std::nullopt;
    }
    return static_cast<std::size_t>(found - names.begin());
  };
  std::optional<std::size_t> which = 0;
  std::optional<std::size_t> axis = 0;
  if (command == "nudge") {
    which = one_of(words[3], {"left", "right", "up", "down"});
  } else if (command == "wrap") {
    which = one_of(words[3], {"table", "flow", "scroll", "stack"});
  } else if (command == "column") {
    which = one_of(words[3], {"add", "remove"});
  } else if (command == "size") {
    axis = one_of(words[3], {"width", "height"});
    which = one_of(words[4], {"own", "fill", "grow"});
  }
  if (!which || !axis) {
    return 2;
  }
  const auto run = [&](std::string_view text) -> Changed {
    if (command == "duplicate") {
      return duplicate(text, path);
    }
    if (command == "nudge") {
      return nudge(text, path, static_cast<Direction>(*which));
    }
    if (command == "wrap") {
      return wrap(text, path, static_cast<Wrap>(*which));
    }
    if (command == "unwrap") {
      return unwrap(text, path);
    }
    if (command == "column") {
      return *which == 0 ? add_column(text, path, true)
                         : remove_column(text, path);
    }
    return set_sizing(text, path, static_cast<Axis>(*axis),
                      static_cast<Sizing>(*which));
  };
  const auto file = layout_file(app, words[1]);
  const auto before = file ? read_text(*file) : std::nullopt;
  if (!before) {
    return 1;
  }
  const Changed made = run(*before);
  if (!made) {
    std::println(stderr, "sqgui: {}.json: {}", words[1], made.error());
    return 1;
  }
  return save_edit(app, words[1], *file, *before, made->text, made->did, force,
                   as_json);
}

/// One edit of a batch, as its command's words (["insert", PATH, VALUE]),
/// to `text`: the text after it, or why not.
[[nodiscard]] std::expected<std::string, std::string>
apply_words(std::string_view text, const JsonValue::Array &words) {
  std::vector<std::string> w;
  for (const JsonValue &word : words) {
    const std::string *s = word.string_if();
    if (s == nullptr) {
      return std::unexpected("an edit is a list of words (strings)");
    }
    w.push_back(*s);
  }
  const auto steps = [&](std::size_t i)
      -> std::expected<std::vector<sqgui::Step>, std::string> {
    auto parsed = sqgui::parse_path(w[i]);
    if (!parsed) {
      return std::unexpected(w[i] + " is not a path (rows[1][0])");
    }
    return *parsed;
  };
  const std::string_view verb = w.empty() ? std::string_view() : w[0];
  const std::size_t want = verb == "unset" || verb == "remove" ? 2
                           : verb == "set" || verb == "insert" || verb == "move"
                               ? 3
                               : 0;
  if (want == 0) {
    return std::unexpected(
        "an edit is set, unset, insert, remove or move, as its words");
  }
  if (w.size() != want) {
    return std::unexpected(std::format("{}: {} words", verb, want));
  }
  const auto a = steps(1);
  if (!a) {
    return std::unexpected(a.error());
  }
  if (verb == "set") {
    return sqgui::set_value(text, *a, value_json(w[2]));
  }
  if (verb == "unset") {
    return sqgui::unset_value(text, *a);
  }
  if (verb == "insert") {
    return sqgui::insert_value(text, *a, value_json(w[2]));
  }
  if (verb == "remove") {
    return sqgui::remove_value(text, *a);
  }
  const auto b = steps(2);
  if (!b) {
    return std::unexpected(b.error());
  }
  return sqgui::move_value(text, *a, *b);
}

int batch(const App &app, std::string_view name, std::string_view edits,
          bool force, bool as_json) {
  const auto parsed = sq::data::parse_json(edits);
  const JsonValue::Array *list = parsed.has_value() ? parsed->array_if() : nullptr;
  if (list == nullptr || list->empty()) {
    std::println(stderr, "sqgui: batch: a JSON list of edits, each its "
                         "command's words: [[\"remove\", \"rows[1]\"]]");
    return 2;
  }
  for (const JsonValue &one : *list) {
    if (one.array_if() == nullptr) {
      std::println(stderr, "sqgui: batch: each edit is a list of words");
      return 2;
    }
  }
  return edit_layout(
      app, name, std::format("{} edits", list->size()), force, as_json,
      [&](std::string_view text) -> std::expected<std::string, std::string> {
        std::string now(text);
        for (std::size_t i = 0; i < list->size(); ++i) {
          auto next = apply_words(now, *(*list)[i].array_if());
          if (!next) {
            return std::unexpected(
                std::format("edit {} of the batch: {}", i + 1, next.error()));
          }
          now = std::move(*next);
        }
        return now;
      });
}

/// A new layout's text: KIND (screen or pane) in SHAPE (empty, list, form,
/// or sheet, a pane's at the bottom), its title its name, a screen's Back at
/// its foot; or why not.
[[nodiscard]] std::expected<std::string, std::string>
new_layout_text(std::string_view name, std::string_view kind,
                std::string_view shape) {
  const bool pane = kind == "pane";
  if (!pane && kind != "screen") {
    return std::unexpected(std::format("{}: a kind is screen or pane", kind));
  }
  if ((shape == "sheet" || shape == "confirm") && !pane) {
    return std::unexpected(
        std::format("a {} is a pane's shape (pane {})", shape, shape));
  }
  if (shape == "confirm") {
    // A question, and No and Yes: both close it; Yes is the app's to wire.
    return std::format(
        "{{\n  \"kind\": \"pane\",\n  \"place\": \"center\",\n"
        "  \"modal\": true,\n  \"rows\": [\n"
        "    [ {{ \"type\": \"label\", \"text\": \"Are you sure?\", "
        "\"span\": 2 }} ],\n"
        "    [ {{ \"type\": \"button\", \"text\": \"No\", \"tap\": \"close\" "
        "}},\n"
        "      {{ \"type\": \"button\", \"text\": \"Yes\", \"tap\": \"close\" "
        "}} ]\n  ]\n}}\n");
  }
  const std::string title = sqgui::json_string(name);
  // A pane closes; a screen goes back.
  const std::string leave =
      pane ? R"({ "type": "button", "text": "Close", "tap": "close" })"
           : R"({ "type": "button", "text": "Back", "tap": "back" })";
  std::string head = "{\n";
  if (pane) {
    head += std::format(
        "  \"kind\": \"pane\",\n  \"place\": \"{}\",\n  \"modal\": true,\n",
        shape == "sheet" ? "bottom" : "center");
  }
  head += "  \"rows\": [\n";
  head +=
      std::format("    [ {{ \"type\": \"label\", \"text\": {} }} ],\n", title);
  std::string body;
  if (shape == "empty" || shape == "sheet") {
    body = "";
  } else if (shape == "list") {
    for (const std::string_view item : {"One", "Two", "Three"}) {
      body += std::format("    [ {{ \"type\": \"button\", \"text\": \"{}\", "
                          "\"fill_x\": true }} ],\n",
                          item);
    }
  } else if (shape == "form") {
    body = "    [ { \"type\": \"label\", \"text\": \"Name\" },\n"
           "      { \"type\": \"text_field\", \"fill_x\": true } ],\n";
  } else {
    return std::unexpected(
        std::format("{}: a shape is empty, list, form, sheet or confirm",
                    shape));
  }
  // A screen's Back at its foot, in a thumb's reach (squared's audit): a
  // growing space between it and the rest. A pane is as tall as it holds.
  if (!pane) {
    body += "    [ { \"type\": \"space\", \"grow\": true } ],\n";
  }
  return head + body + "    [ " + leave + " ]\n  ]\n}\n";
}

/// A layout's name: what sqgui-gen makes a C++ name of (settings, game_over).
[[nodiscard]] bool layout_name_ok(std::string_view name) {
  if (name.empty() || name.size() > 64 || name[0] < 'a' || name[0] > 'z') {
    return false;
  }
  return std::ranges::all_of(name, [](char c) {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
  });
}

int make_layout(const App &app, std::string_view name, std::string_view kind,
                std::string_view shape, bool force, bool as_json) {
  if (app.files.layouts.empty()) {
    std::println(stderr, "sqgui: no layouts folder (--app DIR, --layouts DIR)");
    return 1;
  }
  if (!layout_name_ok(name)) {
    std::println(stderr,
                 "sqgui: {}: a layout's name is lowercase letters, digits and "
                 "_, a letter first",
                 name);
    return 2;
  }
  const fs::path file =
      fs::path(app.files.layouts) / (std::string(name) + ".json");
  std::error_code error;
  if (find_layout(app, name) != nullptr || fs::exists(file, error)) {
    std::println(stderr, "sqgui: {}.json is there already", name);
    return 1;
  }
  const auto text = new_layout_text(name, kind, shape);
  if (!text) {
    std::println(stderr, "sqgui: {}", text.error());
    return 2;
  }
  // No file before: `before` empty, so its undo takes the file away.
  return save_edit(app, name, file, std::string(), *text,
                   std::format("made, a {} ({})", kind, shape), force, as_json);
}

/// Where squared_main pushes its first screen: the C++ file, the name's
/// place in it, and the name (`app.stage.push(layouts::landing)`).
using Landing = sq::gui::LayoutLanding;

/// The landing screen, from the app's C++ (the folder beside layouts/,
/// src/): the first `push(layouts::NAME)` in squared_main's body.
[[nodiscard]] std::expected<Landing, std::string> find_landing(const App &app) {
  if (app.files.layouts.empty()) {
    return std::unexpected("no layouts folder (--app DIR, --layouts DIR)");
  }
  return sq::gui::find_landing(
      app.files.code.empty()
          ? fs::path(app.files.layouts).parent_path() / "src"
          : fs::path(app.files.code));
}

/// squared's built-in screens an app adds by name: its type, and the module
/// that has it.
struct BuiltIn {
  std::string_view name;
  std::string_view type;
  std::string_view module;
  std::string_view library; ///< in build.lua's app.libraries
  /// squared_main's line, {stage} the push's receiver and {id} the app's
  /// package (build.lua's app.package, else its name); "" adds the screen.
  std::string_view starts = {};
  /// A file the app's assets start with, when it has none: its name and text.
  std::string_view asset = {};
  std::string_view asset_text = {};
};
constexpr std::array built_ins{
    // The preferences opened, the cards of settings.json (the GUI editor's)
    // declared, the screen added: squared's start_settings (cards: squared
    // with the settings cards; an older one reads only "sections").
    BuiltIn{"settings", "sq::SettingsScreen", "sq.settings", "settings",
            "sq::start_settings({stage}, \"{id}\");", "settings.json",
            "{\"cards\": []}\n"},
};

/// build.lua's app.<field> as written ("name = \"x\""), or "".
std::string app_field(std::string_view build_text, std::string_view field) {
  const std::regex is(std::format(R"re((^|[{{,\s]){}\s*=\s*"([^"]*)")re", field));
  std::match_results<std::string_view::const_iterator> m;
  return std::regex_search(build_text.begin(), build_text.end(), m, is)
             ? m.str(2)
             : std::string();
}

/// build.lua's `app = {...}`: where its fields start (after the `{`) and
/// where its `}` is. Strings and `--` comments are skipped, so a brace in
/// either is not counted.
std::optional<std::pair<std::size_t, std::size_t>>
app_table(std::string_view text) {
  static const std::regex start(R"((^|\n)[ \t]*app[ \t]*=[ \t]*\{)");
  std::match_results<std::string_view::const_iterator> m;
  if (!std::regex_search(text.begin(), text.end(), m, start)) {
    return std::nullopt;
  }
  const auto open = static_cast<std::size_t>(m.position(0) + m.length(0));
  int depth = 1;
  for (std::size_t i = open; i < text.size(); ++i) {
    const char c = text[i];
    if (c == '"' || c == '\'') {
      for (++i; i < text.size() && text[i] != c; ++i) {
        if (text[i] == '\\') {
          ++i;
        }
      }
    } else if (text.substr(i, 2) == "--") {
      i = std::min(text.find('\n', i), text.size());
    } else if (c == '{') {
      ++depth;
    } else if (c == '}' && --depth == 0) {
      return std::pair{open, i};
    }
  }
  return std::nullopt;
}

int add_built_in(const App &app, std::string_view name, bool as_json) {
  const auto built = std::ranges::find(built_ins, name, &BuiltIn::name);
  if (built == built_ins.end()) {
    std::string known;
    for (const BuiltIn &b : built_ins) {
      known += (known.empty() ? "" : ", ") + std::string(b.name);
    }
    std::println(stderr, "sqgui: no built-in {} (there is {})", name, known);
    return 2;
  }
  if (find_layout(app, name) != nullptr) {
    std::println(stderr,
                 "sqgui: a layout is named {}: `push {}` would mean both", name,
                 name);
    return 1;
  }
  auto found = find_landing(app);
  if (!found) {
    std::println(stderr, "sqgui: {}", found.error());
    return 1;
  }
  std::string text = found->text;
  const std::string adds = std::format("add<{}>", built->type);
  const std::string starts_call =
      built->starts.empty()
          ? std::string()
          : std::string(built->starts.substr(0, built->starts.find('{')));
  if (text.find(adds) != std::string::npos ||
      (!starts_call.empty() && text.find(starts_call) != std::string::npos)) {
    std::println(stderr, "sqgui: {} is added already ({})", name,
                 found->file.string());
    return 1;
  }
  // Above squared_main's first push, as it is written: `app.stage.add<T>();`
  // with the push's receiver and indent.
  const std::size_t line = text.rfind('\n', found->at) + 1;
  const std::size_t push = text.rfind(".push", found->at);
  const std::size_t indent_end = text.find_first_not_of(" \t", line);
  const std::string indent = text.substr(line, indent_end - line);
  const std::string receiver = text.substr(indent_end, push - indent_end);
  const fs::path build =
      fs::path(app.files.layouts).parent_path().parent_path() / "build.lua";
  std::string build_text = read_text(build).value_or("");
  if (built->starts.empty()) {
    text.insert(line, std::format("{}{}.{}();\n", indent, receiver, adds));
  } else {
    std::string id = app_field(build_text, "package");
    if (id.empty()) {
      id = app_field(build_text, "name");
    }
    if (id.empty()) {
      std::println(stderr, "sqgui: {} names no app.package: the preferences need one",
                   build.string());
      return 1;
    }
    std::string call(built->starts);
    for (const auto &[from, to] : {std::pair<std::string_view, std::string_view>{"{stage}", receiver},
                                   std::pair<std::string_view, std::string_view>{"{id}", id}}) {
      call.replace(call.find(from), from.size(), to);
    }
    text.insert(line, indent + call + "\n");
  }
  // Its module, after the file's last import, unless it is there.
  const std::string import_line = std::format("import {};", built->module);
  if (text.find(import_line) == std::string::npos) {
    static const std::regex imports(R"((^|\n)import [\w.:]+;[^\n]*)");
    std::size_t after = std::string::npos;
    for (std::sregex_iterator i(text.begin(), text.end(), imports), end;
         i != end; ++i) {
      after = static_cast<std::size_t>(i->position(0) + i->length(0));
    }
    if (after == std::string::npos) {
      std::println(stderr, "sqgui: {} imports nothing: add {} by hand",
                   found->file.string(), import_line);
      return 1;
    }
    text.insert(after, "\n" + import_line);
  }
  // names.json's screens: what a tap may push.
  const fs::path names =
      app.files.names.empty()
          ? fs::path(app.files.layouts).parent_path() / "names.json"
          : fs::path(app.files.names);
  std::string names_text = read_text(names).value_or("{\n}\n");
  const auto parsed = sq::data::parse_json(names_text);
  if (!parsed.has_value()) {
    std::println(stderr, "sqgui: {} does not read", names.string());
    return 1;
  }
  const JsonValue *screens = parsed->find("screens");
  const JsonValue::Array *list =
      screens != nullptr ? screens->array_if() : nullptr;
  const std::string quoted = sqgui::json_string(name);
  std::expected<std::string, std::string> edited =
      list == nullptr
          ? sqgui::set_value(names_text, *sqgui::parse_path("screens"),
                             "[" + quoted + "]")
          : sqgui::insert_value(
                names_text,
                *sqgui::parse_path(std::format("screens[{}]", list->size())),
                quoted);
  if (!edited) {
    std::println(stderr, "sqgui: {}: {}", names.string(), edited.error());
    return 1;
  }
  // build.lua's app.libraries: the module linked (it is outside squared.all).
  const std::string library = sqgui::json_string(built->library);
  static const std::regex libraries(R"(libraries\s*=\s*\{([^}]*)\})");
  std::smatch m;
  if (std::regex_search(build_text, m, libraries)) {
    if (m.str(1).find(library) == std::string::npos) {
      const bool empty =
          m.str(1).find_first_not_of(" \t\n") == std::string::npos;
      build_text.insert(static_cast<std::size_t>(m.position(1)),
                        empty ? library : library + ", ");
    }
  } else if (const auto table = app_table(build_text)) {
    const auto [open, close] = *table;
    const std::string_view inside =
        std::string_view(build_text).substr(open, close - open);
    const std::string field = std::format("libraries = {{{}}}", library);
    if (inside.contains('\n')) {
      // Over lines: a line of its own, first.
      build_text.insert(build_text.find('\n', open) + 1,
                        std::format("  {},\n", field));
    } else if (const std::size_t last = inside.find_last_not_of(" \t,");
               last == std::string_view::npos) {
      build_text.insert(close, field); // app = {}
    } else {
      // On one line: last, before its }.
      build_text.insert(open + last + 1, ", " + field);
    }
  } else {
    std::println(
        stderr, "sqgui: no app = {{...}} in {}: add libraries = {{{}}} by hand",
        build.string(), library);
    return 1;
  }
  if (!write_text(found->file, text) || !write_text(names, *edited) ||
      !write_text(build, build_text)) {
    std::println(stderr, "sqgui: {}, {} or {} could not be written",
                 found->file.string(), names.string(), build.string());
    return 1;
  }
  // The file its assets start with, unless they have it: in sq_app/assets
  // (sq_android/assets in a workspace of the older shape that has those).
  std::string wrote;
  if (!built->asset.empty()) {
    const fs::path root = build.parent_path();
    fs::path assets = root / "sq_app" / "assets";
    std::error_code error;
    if (!fs::is_directory(assets, error) &&
        fs::is_directory(root / "sq_android" / "assets", error)) {
      assets = root / "sq_android" / "assets";
    }
    const fs::path file = assets / built->asset;
    if (!fs::exists(file, error)) {
      fs::create_directories(assets, error);
      if (!write_text(file, std::string(built->asset_text))) {
        std::println(stderr, "sqgui: {} could not be written", file.string());
        return 1;
      }
      wrote = ", " + fs::relative(file, root, error).string();
    }
  }
  const std::string did = std::format("{} added ({}, names.json{})", name,
                                      found->file.filename().string(), wrote);
  std::println("{}", as_json ? json_text(JsonValue(JsonValue::Object{
                                             {"changed", JsonValue(true)},
                                             {"did", JsonValue(did)}}),
                                         true)
                             : did);
  return 0;
}

int rename_layout(const App &app, std::string_view from, std::string_view to,
                  bool as_json) {
  if (find_layout(app, from) == nullptr || app.files.layouts.empty()) {
    std::println(stderr, "sqgui: no layout {} (sqgui list)", from);
    return 1;
  }
  if (!layout_name_ok(to)) {
    std::println(stderr,
                 "sqgui: {}: a layout's name is lowercase letters, digits and "
                 "_, a letter first",
                 to);
    return 2;
  }
  const fs::path dir(app.files.layouts);
  std::error_code error;
  if (find_layout(app, to) != nullptr ||
      fs::exists(dir / (std::string(to) + ".json"), error) ||
      std::ranges::contains(app.schema.screens, to)) {
    std::println(stderr, "sqgui: {} is a layout or a C++ screen already", to);
    return 1;
  }
  // Every tap that goes to it, in every layout: `push`, `replace` or
  // `open` and its name, the name changed in place.
  const std::regex tap(std::format(
      R"(("tap"\s*:\s*"(?:push|replace|open) +){}")", std::string(from)));
  const std::string to_tap = std::format("$1{}\"", to);
  std::vector<std::pair<fs::path, std::string>> writes;
  std::size_t taps = 0;
  for (const fs::directory_entry &entry : fs::directory_iterator(dir, error)) {
    if (entry.path().extension() != ".json") {
      continue;
    }
    const auto text = read_text(entry.path());
    if (!text) {
      continue;
    }
    const auto found = static_cast<std::size_t>(
        std::distance(std::sregex_iterator(text->begin(), text->end(), tap),
                      std::sregex_iterator()));
    if (found > 0) {
      taps += found;
      writes.emplace_back(entry.path(), std::regex_replace(*text, tap, to_tap));
    }
  }
  // squared_main's first push, when it is this one.
  bool was_landing = false;
  if (auto found = find_landing(app); found && found->name == from) {
    std::string text = found->text;
    text.replace(found->at, from.size(), to);
    writes.emplace_back(found->file, std::move(text));
    was_landing = true;
  }
  for (const auto &[path, text] : writes) {
    if (!write_text(path, text)) {
      std::println(stderr, "sqgui: {} could not be written", path.string());
      return 1;
    }
  }
  fs::rename(dir / (std::string(from) + ".json"),
             dir / (std::string(to) + ".json"), error);
  if (error) {
    std::println(stderr, "sqgui: {}.json could not be renamed: {}", from,
                 error.message());
    return 1;
  }
  const std::string did = std::format(
      "{} renamed {} ({} tap{}{}; undo: sqgui rename {} {})", from, to, taps,
      taps == 1 ? "" : "s", was_landing ? ", the landing" : "", to, from);
  std::println("{}", as_json ? json_text(JsonValue(JsonValue::Object{
                                             {"changed", JsonValue(true)},
                                             {"did", JsonValue(did)}}),
                                         true)
                             : did);
  return 0;
}

int landing(const App &app, std::optional<std::string_view> to, bool as_json) {
  auto found = find_landing(app);
  if (!found) {
    std::println(stderr, "sqgui: {}", found.error());
    return 1;
  }
  const std::string was = found->name;
  if (to && *to != was) {
    const sqgui::Read *layout = find_layout(app, *to);
    if (layout == nullptr) {
      std::println(stderr, "sqgui: no layout {} (sqgui list)", *to);
      return 1;
    }
    if (layout->layout.kind == sq::gui::LayoutKind::pane) {
      std::println(stderr, "sqgui: {} is a pane: the landing is a screen", *to);
      return 1;
    }
    std::string text = found->text;
    text.replace(found->at, was.size(), *to);
    if (!write_text(found->file, text)) {
      std::println(stderr, "sqgui: {} could not be written",
                   found->file.string());
      return 1;
    }
    found->name = std::string(*to);
  }
  const bool changed = found->name != was;
  if (as_json) {
    std::println(
        "{}",
        json_text(
            JsonValue(JsonValue::Object{
                {"landing", JsonValue(found->name)},
                {"was", JsonValue(was)},
                {"changed", JsonValue(changed)},
                {"file", JsonValue(found->file.string())},
                {"line", JsonValue(static_cast<std::int64_t>(found->line))},
                {"did", JsonValue(changed ? std::format("landing: {} (was {})",
                                                        found->name, was)
                                          : std::format("landing: {}", was))}}),
            true));
  } else {
    std::println("{}{}  ({}:{})", found->name,
                 changed ? std::format(" (was {})", was) : std::string(),
                 found->file.string(), found->line);
  }
  return 0;
}

int undo(const App &app, std::string_view name, bool as_json) {
  const auto file = layout_file(app, name);
  if (!file) {
    return 1;
  }
  const fs::path folder = undo_folder(*file);
  const std::vector<int> steps = undo_steps(folder);
  if (steps.empty()) {
    std::println(stderr, "sqgui: nothing to undo in {}.json", name);
    return 1;
  }
  const fs::path before_file =
      folder / std::format("{:04}.before", steps.back());
  const fs::path after_file = folder / std::format("{:04}.after", steps.back());
  const auto before = read_text(before_file);
  const auto after = read_text(after_file);
  const auto now = read_text(*file);
  if (!before || !after || !now) {
    std::println(stderr, "sqgui: the undo step for {}.json could not be read",
                 name);
    return 1;
  }
  if (*now != *after) {
    std::println(stderr,
                 "sqgui: {}.json changed since sqgui's last edit: not undone "
                 "(its undo steps are in {})",
                 name, folder.string());
    return 1;
  }
  std::error_code error;
  // An empty step before: sqgui new made the file, so undo takes it away.
  if (before->empty() ? !fs::remove(*file, error)
                      : !write_text(*file, *before)) {
    std::println(stderr, "sqgui: {} could not be written", file->string());
    return 1;
  }
  fs::remove(before_file, error);
  fs::remove(after_file, error);
  std::println("{}",
               as_json
                   ? json_text(JsonValue(JsonValue::Object{
                                   {"undone", JsonValue(true)},
                                   {"layout", JsonValue(std::string(name))},
                                   {"left", JsonValue(static_cast<std::int64_t>(
                                                steps.size() - 1))}}),
                               true)
                   : std::format("{}.json: undone ({} more to undo)", name,
                                 steps.size() - 1));
  return 0;
}

} // namespace

int main(int argc, char **argv) {
  std::vector<std::string_view> args(argv + 1, argv + argc);
  std::optional<std::string> app_dir, names_file, layouts_dir;
  bool as_json = false;
  bool force = false;
  std::vector<std::string_view> words;
  for (std::size_t i = 0; i < args.size(); ++i) {
    const std::string_view a = args[i];
    if (a == "--help" || a == "-h" || a == "help") {
      return usage(stdout, 0);
    }
    if (a == "--json") {
      as_json = true;
    } else if (a == "--force") {
      force = true;
    } else if (a == "--app" || a == "--names" || a == "--layouts") {
      if (i + 1 >= args.size()) {
        return usage();
      }
      const std::string value(args[++i]);
      (a == "--app"     ? app_dir
       : a == "--names" ? names_file
                        : layouts_dir) = value;
    } else if (a.starts_with("--")) {
      return usage();
    } else {
      words.push_back(a);
    }
  }
  if (words.empty()) {
    return usage();
  }
  const std::string_view command = words[0];
  constexpr std::array<std::string_view, 6> structural{
      "duplicate", "nudge", "wrap", "unwrap", "column", "size"};
  const bool shapes = std::ranges::contains(structural, command);
  const std::size_t want =
      shapes ? (command == "size"                                ? 5
                : command == "duplicate" || command == "unwrap" ? 3
                                                                : 4)
      : command == "show" || command == "undo" || command == "add"      ? 2
      : command == "get" || command == "unset" || command == "remove" ||
              command == "batch" || command == "rename"
          ? 3
      : command == "set" || command == "insert" || command == "move" ||
              command == "new"
          ? 4
                                                                      : 1;
  if (command != "list" && command != "show" && command != "get" &&
      command != "check" && command != "map" && command != "names" &&
      command != "view" && command != "set" && command != "unset" &&
      command != "undo" && command != "insert" && command != "remove" &&
      command != "move" && command != "batch" && command != "new" &&
      command != "landing" && command != "add" && command != "rename" &&
      !shapes) {
    std::println(stderr, "sqgui: no command {} (sqgui --help)", command);
    return 2;
  }
  if (words.size() != want && !(command == "landing" && words.size() <= 2)) {
    return usage();
  }

  Files files;
  if (app_dir || names_file || layouts_dir) {
    std::error_code error;
    if (app_dir) {
      // The app's workspace: sq/layouts and sq/names.json beside the app
      // (sq_app); in the older shape, in the app itself.
      const fs::path dir(*app_dir);
      const fs::path sq = dir.parent_path() / "sq";
      const fs::path at = fs::is_directory(sq / "layouts", error) ||
                                  fs::is_regular_file(sq / "names.json", error)
                              ? sq
                              : dir;
      if (fs::is_regular_file(at / "names.json", error)) {
        files.names = (at / "names.json").string();
      }
      if (fs::is_directory(at / "layouts", error)) {
        files.layouts = (at / "layouts").string();
      }
      // squared_main: in the app's own src, whichever shape.
      if (fs::is_directory(dir / "src", error)) {
        files.code = (dir / "src").string();
      }
    }
    if (names_file) {
      files.names = *names_file;
    }
    if (layouts_dir) {
      files.layouts = *layouts_dir;
    }
  } else {
    auto asked = ask_square();
    if (!asked) {
      std::println(stderr, "sqgui: {}", asked.error());
      return 1;
    }
    files = std::move(*asked);
  }
  const App app = read_app(files);
  if (app.names_unreadable) {
    std::println(stderr, "sqgui: {} could not be read", files.names);
    return 1;
  }
  if (command == "list") {
    return list(app, as_json);
  }
  if (command == "show") {
    return show(app, words[1], as_json);
  }
  if (command == "get") {
    return get(app, words[1], words[2], as_json);
  }
  if (command == "check") {
    return check(app, as_json);
  }
  if (command == "map") {
    return map(app, as_json);
  }
  if (command == "view") {
    return run_face(app);
  }
  if (command == "set") {
    return set(app, words[1], words[2], words[3], force, as_json);
  }
  if (command == "unset") {
    return unset(app, words[1], words[2], force, as_json);
  }
  if (command == "insert") {
    return insert(app, words[1], words[2], words[3], force, as_json);
  }
  if (command == "remove") {
    return remove(app, words[1], words[2], force, as_json);
  }
  if (command == "move") {
    return move(app, words[1], words[2], words[3], force, as_json);
  }
  if (shapes) {
    return structure(app, words, force, as_json);
  }
  if (command == "undo") {
    return undo(app, words[1], as_json);
  }
  if (command == "batch") {
    return batch(app, words[1], words[2], force, as_json);
  }
  if (command == "rename") {
    return rename_layout(app, words[1], words[2], as_json);
  }
  if (command == "add") {
    return add_built_in(app, words[1], as_json);
  }
  if (command == "landing") {
    return landing(app,
                   words.size() > 1 ? std::optional(words[1]) : std::nullopt,
                   as_json);
  }
  if (command == "new") {
    return make_layout(app, words[1], words[2], words[3], force, as_json);
  }
  return names(app, as_json);
}
