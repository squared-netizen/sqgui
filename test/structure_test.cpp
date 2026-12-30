// sqgui.structure and sqgui.history: the editor's named commands on a
// layout's text, and undo and redo of it. Each command's text is compiled as
// the build compiles it (squared's LayoutBook), so none can write a file the
// build would stop for; and each is undone to the byte it was before.

import sq.gui;
import sqgui.edit;
import sqgui.history;
import sqgui.structure;
import std;

#include <stdio.h>

using namespace sqgui;

namespace {

int failures = 0;

#define CHECK(...)                                                             \
  do {                                                                         \
    if (!(__VA_ARGS__)) {                                                      \
      std::fprintf(stderr, "structure_test.cpp:%d: %s\n", __LINE__,            \
                   #__VA_ARGS__);                                              \
      ++failures;                                                              \
    }                                                                          \
  } while (false)

namespace fs = std::filesystem;

/// The build's reader, on one file.
class Build {
public:
  Build() : folder_(fs::temp_directory_path() / "sqgui-structure-test") {
    fs::remove_all(folder_);
    fs::create_directories(folder_);
  }
  ~Build() { fs::remove_all(folder_); }
  /// The layout compiles; else its first problem, said.
  bool takes(std::string_view text) {
    std::ofstream(folder_ / "one.json") << text;
    book_.read({{}, folder_, {}});
    if (book_.compile(0)) {
      return true;
    }
    std::fprintf(
        stderr, "  %s: %s\n  %s\n", book_.problems().front().where.c_str(),
        book_.problems().front().what.c_str(), std::string(text).c_str());
    return false;
  }

private:
  fs::path folder_;
  sq::gui::LayoutBook book_;
};

/// The layout's shape in a line: a row's widgets between |, rows by /, what
/// a container holds in brackets, each by its text (or type).
std::string shape(std::string_view text, const std::string &path = "",
                  bool node = false) {
  const auto value = [&](const std::string &at) -> std::string {
    const auto steps = parse_path(at);
    const auto found = find_value(text, *steps);
    return found ? std::string(
                       text.substr(found->begin, found->end - found->begin))
                 : std::string();
  };
  const auto quoted = [&](const std::string &at) {
    const std::string v = value(at);
    return v.size() >= 2 ? v.substr(1, v.size() - 2) : v;
  };
  const std::string dot = path.empty() ? "" : path + ".";
  if (node) {
    const std::string type = quoted(dot + "type");
    if (type == "space") {
      return "_";
    }
    if (type == "scroll") {
      return "scroll[" + shape(text, dot + "node", true) + "]";
    }
    if (type == "flow" || type == "stack") {
      std::string out = type + "[";
      const std::size_t n = *list_size(text, *parse_path(dot + "nodes"));
      for (std::size_t i = 0; i < n; ++i) {
        out += (i ? "|" : "") +
               shape(text, dot + "nodes[" + std::to_string(i) + "]", true);
      }
      return out + "]";
    }
    if (type != "table") {
      const std::string said = quoted(dot + "text");
      return said.empty() ? type : said;
    }
  }
  std::string out = node ? "table[" : "";
  const std::size_t rows = *list_size(text, *parse_path(dot + "rows"));
  for (std::size_t r = 0; r < rows; ++r) {
    const std::string row = dot + "rows[" + std::to_string(r) + "]";
    out += r ? " / " : "";
    for (std::size_t c = 0; c < *list_size(text, *parse_path(row)); ++c) {
      out += (c ? "|" : "") +
             shape(text, row + "[" + std::to_string(c) + "]", true);
    }
  }
  return out + (node ? "]" : "");
}

std::string label(std::string_view words, std::string_view more = "") {
  return "{\"type\": \"label\", \"text\": \"" + std::string(words) + "\"" +
         std::string(more) + "}";
}
/// Rows of labels: "A|B / C".
std::string rows_of(std::string_view shape) {
  std::string out = "{\n  \"note\": \"kept\",\n  \"rows\": [\n    [";
  for (const char c : shape) {
    if (c == '/') {
      out += "],\n    [";
    } else if (c == '|') {
      out += ", ";
    } else if (c == '_') {
      out += R"({"type": "space"})";
    } else if (c != ' ') {
      out += label(std::string_view(&c, 1));
    }
  }
  return out + "]\n  ]\n}\n";
}

struct Case {
  std::string_view before;
  std::string_view after;
  std::string_view select;
};

} // namespace

int main() {
  Build build;
  History history;
  /// A command's shape and selection, as wanted; the build takes it, and
  /// undone it is the text before, byte for byte.
  const auto check = [&](int line, std::string_view before, const Changed &made,
                         std::string_view after, std::string_view select) {
    if (!made) {
      std::fprintf(stderr, "structure_test.cpp:%d: refused: %s\n", line,
                   made.error().c_str());
      ++failures;
      return;
    }
    const std::string got = shape(made->text);
    if (got != after || made->select != select) {
      std::fprintf(stderr, "structure_test.cpp:%d: %s at %s, wanted %s at %s\n",
                   line, got.c_str(), made->select.c_str(),
                   std::string(after).c_str(), std::string(select).c_str());
      ++failures;
    }
    CHECK(build.takes(made->text));
    CHECK(made->did.size() > 4);
    history.record(before, made->text, made->did);
    const auto back = history.undo(made->text);
    CHECK(back && back->text == before && back->did == made->did);
    const auto again = history.redo(before);
    CHECK(again && again->text == made->text);
  };
#define DOES(before, call, after, select)                                      \
  do {                                                                         \
    const std::string text = before;                                           \
    check(__LINE__, text, call, after, select);                                \
  } while (false)
#define REFUSED(before, call)                                                  \
  do {                                                                         \
    const std::string whole = before;                                          \
    const Changed made = [&](std::string_view text) -> Changed {               \
      return call;                                                             \
    }(whole);                                                                  \
    CHECK(!made && !made.error().empty());                                     \
  } while (false)

  const std::string n = label("N");
  // Insert: each side of a cell, a row, an empty cell, the end.
  DOES(rows_of("A|B / C"), insert_at(text, "rows[0][1]", Where::before, n),
       "A|N|B / C", "rows[0][1]");
  DOES(rows_of("A|B / C"), insert_at(text, "rows[0][1]", Where::after, n),
       "A|B|N / C", "rows[0][2]");
  DOES(rows_of("A|B / C"), insert_at(text, "rows[0][1]", Where::above, n),
       "N / A|B / C", "rows[0][0]");
  DOES(rows_of("A|B / C"), insert_at(text, "rows[0][1]", Where::below, n),
       "A|B / N / C", "rows[1][0]");
  DOES(rows_of("A|B / C"), insert_at(text, "rows[0]", Where::into, n),
       "A|B|N / C", "rows[0][2]");
  DOES(rows_of("A|B / C"), insert_at(text, "rows[1]", Where::before, n),
       "A|B / N / C", "rows[1][0]");
  DOES(rows_of("A / C"), insert_at(text, "", Where::after, n), "A / C / N",
       "rows[2][0]");
  DOES(R"({"rows": []})", insert_at(text, "", Where::after, n), "N",
       "rows[0][0]");
  {
    // Into an empty cell: in its place, with its cell's keys.
    const std::string text =
        R"({"rows": [[{"type": "space", "grow_x": true, "span": 2}]]})";
    const auto made = insert_at(text, "rows[0][0]", Where::into, n);
    CHECK(made && made->text.contains(R"("grow_x": true, "span": 2)") &&
          shape(made->text) == "N");
  }
  REFUSED(rows_of("A"), insert_at(text, "rows[0][0]", Where::into, n));

  // Remove: the row with its last widget; what is near is selected.
  DOES(rows_of("A|B / C"), remove_at(text, "rows[0][0]"), "B / C",
       "rows[0][0]");
  DOES(rows_of("A|B / C"), remove_at(text, "rows[0][1]"), "A / C",
       "rows[0][0]");
  DOES(rows_of("A|B / C / D"), remove_at(text, "rows[1][0]"), "A|B / D",
       "rows[1][0]");
  DOES(rows_of("A|B / C"), remove_at(text, "rows[0]"), "C", "rows[0]");
  DOES(rows_of("A"), remove_at(text, "rows[0][0]"), "", "");
  REFUSED(rows_of("A"), remove_at(text, ""));
  REFUSED(rows_of("A"), remove_at(text, "rows[4][0]"));

  DOES(rows_of("A|B"), duplicate(text, "rows[0][0]"), "A|A|B", "rows[0][1]");
  DOES(rows_of("A|B / C"), duplicate(text, "rows[0]"), "A|B / A|B / C",
       "rows[1]");

  // A nudge: one step seen at a time, and the opposite takes it back.
  DOES(rows_of("A|B|C"), nudge(text, "rows[0][0]", Direction::right), "B|A|C",
       "rows[0][1]");
  DOES(rows_of("A|B|C"), nudge(text, "rows[0][2]", Direction::left), "A|C|B",
       "rows[0][1]");
  DOES(rows_of("A / B|C"), nudge(text, "rows[1][1]", Direction::up),
       "A / C / B", "rows[1][0]");
  DOES(rows_of("A / C / B"), nudge(text, "rows[1][0]", Direction::up),
       "A|C / B", "rows[0][1]");
  DOES(rows_of("A|C / B"), nudge(text, "rows[0][1]", Direction::down),
       "A / C / B", "rows[1][0]");
  DOES(rows_of("A / C / B"), nudge(text, "rows[1][0]", Direction::down),
       "A / C|B", "rows[1][0]");
  DOES(rows_of("A / C|B"), nudge(text, "rows[1][0]", Direction::up),
       "A / C / B", "rows[1][0]");
  DOES(rows_of("A|B / C"), nudge(text, "rows[1]", Direction::up), "C / A|B",
       "rows[0]");
  REFUSED(rows_of("A|B"), nudge(text, "rows[0][0]", Direction::left));
  REFUSED(rows_of("A / B"), nudge(text, "rows[0][0]", Direction::up));
  REFUSED(rows_of("A / B"), nudge(text, "rows[1][0]", Direction::down));
  REFUSED(rows_of("A / B"), nudge(text, "rows[1]", Direction::left));

  // A move to a drawn target: across rows, its old row gone when emptied.
  DOES(rows_of("A / B|C / D"),
       move_to(text, "rows[0][0]", "rows[1][1]", Where::before), "B|A|C / D",
       "rows[0][1]");
  DOES(rows_of("A / B|C / D"),
       move_to(text, "rows[2][0]", "rows[0][0]", Where::above), "D / A / B|C",
       "rows[0][0]");
  DOES(rows_of("A|B|C"),
       move_to(text, "rows[0][0]", "rows[0][2]", Where::after), "B|C|A",
       "rows[0][2]");
  DOES(rows_of("A|B / C|_"),
       move_to(text, "rows[0][0]", "rows[1][1]", Where::into), "B / C|A",
       "rows[1][1]");
  DOES(rows_of("A / C|_"),
       move_to(text, "rows[0][0]", "rows[1][1]", Where::into), "C|A",
       "rows[0][1]");
  DOES(rows_of("A / B / C"),
       move_to(text, "rows[2]", "rows[0][0]", Where::above), "C / A / B",
       "rows[0]");
  REFUSED(rows_of("A|B"),
          move_to(text, "rows[0][0]", "rows[0][1]", Where::before));
  REFUSED(rows_of("A / B"),
          move_to(text, "rows[0][0]", "rows[1][0]", Where::above));
  REFUSED(rows_of("A"),
          move_to(text, "rows[0][0]", "rows[0][0]", Where::after));

  // Wrap and unwrap: back to what it was; the container takes the cell.
  for (const auto &[in, name] :
       {std::pair{Wrap::table, "table"}, std::pair{Wrap::flow, "flow"},
        std::pair{Wrap::scroll, "scroll"}, std::pair{Wrap::stack, "stack"}}) {
    const std::string held = std::string(name) + "[A]|B";
    DOES(rows_of("A|B"), wrap(text, "rows[0][0]", in), held, "rows[0][0]");
    const std::string grown =
        "{\"rows\": [[" +
        label("A", R"(, "grow_x": true, "span": 2, "pad": 8)") + "]]}";
    const auto wrapped = wrap(grown, "rows[0][0]", in);
    CHECK(wrapped && build.takes(wrapped->text));
    CHECK(wrapped &&
          sizing_of(wrapped->text, "rows[0][0]", Axis::x) == Sizing::grow);
    const auto un = unwrap(wrapped->text, "rows[0][0]");
    CHECK(un && shape(un->text) == "A" && un->text.contains("\"span\": 2") &&
          un->text.contains("\"pad\": 8"));
  }
  DOES(rows_of("A / B|C"), wrap(text, "rows[1]", Wrap::table), "A / table[B|C]",
       "rows[1][0]");
  DOES(rows_of("A / B|C"), wrap(text, "rows[1]", Wrap::flow), "A / flow[B|C]",
       "rows[1][0]");
  DOES(rows_of("A / B|C"), wrap(text, "rows[1]", Wrap::scroll),
       "A / scroll[table[B|C]]", "rows[1][0]");
  {
    // A table of two rows, alone in its row: its rows take its place.
    const std::string text = "{\"rows\": [[" + label("A") +
                             "], [{\"type\": \"table\", \"rows\": [[" +
                             label("B") + ", " + label("C") + "], [" +
                             label("D") + "]]}]]}";
    check(__LINE__, text, unwrap(text, "rows[1][0]"), "A / B|C / D", "rows[1]");
    // Beside another widget they have nowhere to go: said, not guessed.
    const auto beside = insert_at(text, "rows[1][0]", Where::after, n);
    CHECK(beside && !unwrap(beside->text, "rows[1][0]"));
    // Inside it: a nudge, a delete that empties it.
    check(__LINE__, text, nudge(text, "rows[1][0].rows[1][0]", Direction::up),
          "A / table[B|C|D]", "rows[1][0].rows[0][2]");
    REFUSED(text, move_to(text, "rows[1][0]", "rows[1][0].rows[0][0]",
                          Where::before));
    check(__LINE__, text,
          move_to(text, "rows[0][0]", "rows[1][0].rows[1][0]", Where::after),
          "table[B|C / D|A]", "rows[0][0].rows[1][1]");
  }
  {
    const std::string text =
        "{\"rows\": [[{\"type\": \"table\", \"rows\": [[" + label("B") +
        "]]}, {\"type\": \"flow\", \"nodes\": [" + label("C") + ", " +
        label("D") + "]}, {\"type\": \"scroll\", \"node\": " + label("E") +
        "}]]}";
    check(__LINE__, text, remove_at(text, "rows[0][0].rows[0][0]"),
          "table[_]|flow[C|D]|scroll[E]", "rows[0][0].rows[0][0]");
    check(__LINE__, text, remove_at(text, "rows[0][2].node"),
          "table[B]|flow[C|D]|scroll[_]", "rows[0][2].node");
    check(__LINE__, text, insert_at(text, "rows[0][1]", Where::into, n),
          "table[B]|flow[C|D|N]|scroll[E]", "rows[0][1].nodes[2]");
    check(__LINE__, text, nudge(text, "rows[0][1].nodes[0]", Direction::down),
          "table[B]|flow[D|C]|scroll[E]", "rows[0][1].nodes[1]");
    check(__LINE__, text, unwrap(text, "rows[0][1]"), "table[B]|C|D|scroll[E]",
          "rows[0][1]");
    REFUSED(text, nudge(text, "rows[0][2].node", Direction::up));
    REFUSED(text, insert_at(text, "rows[0][2].node", Where::before, n));
    REFUSED(text, duplicate(text, "rows[0][2].node"));
    CHECK(holder_of("rows[0][2].node") == "rows[0][2]" &&
          holder_of("rows[0][2]") == "rows[0]" && holder_of("rows[0]") == "" &&
          holder_of("rows[0][1].nodes[1]") == "rows[0][1]" &&
          holder_of("rows[1][0].rows[2]") == "rows[1][0]");
  }

  // Columns: a space where a row goes past it, a span over it one wider.
  DOES(rows_of("A|B / C / D|E"), add_column(text, "rows[0][0]", true),
       "A|_|B / C / D|_|E", "rows[0][1]");
  DOES(rows_of("A|B / C"), add_column(text, "rows[1][0]", true), "A|_|B / C|_",
       "rows[1][1]");
  DOES(rows_of("A|B / C|D / E"), remove_column(text, "rows[0][0]"), "B / D",
       "rows[0][0]");
  {
    const std::string text = "{\"rows\": [[" + label("A") + ", " + label("B") +
                             "], [" + label("W", ", \"span\": 2") + "]]}";
    const auto wider = add_column(text, "rows[0][0]", true);
    CHECK(wider && wider->text.contains("\"span\": 3") &&
          build.takes(wider->text));
    const auto narrower = remove_column(text, "rows[0][1]");
    CHECK(narrower && !narrower->text.contains("span") &&
          shape(narrower->text) == "A / W" && narrower->select == "rows[0][0]");
  }

  // Sizing: one key for each way, the others gone; the rest of the file kept.
  {
    const std::string text = rows_of("A");
    auto now = set_sizing(text, "rows[0][0]", Axis::x, Sizing::grow);
    CHECK(now && now->text.contains("\"grow_x\": true"));
    now = set_sizing(now->text, "rows[0][0]", Axis::y, Sizing::grow);
    CHECK(now && now->text.contains("\"grow\": true") &&
          !now->text.contains("grow_x"));
    now = set_sizing(now->text, "rows[0][0]", Axis::x, Sizing::fill);
    CHECK(now && now->text.contains("\"grow_y\": true") &&
          now->text.contains("\"fill_x\": true") &&
          !now->text.contains("\"grow\""));
    CHECK(sizing_of(now->text, "rows[0][0]", Axis::x) == Sizing::fill &&
          sizing_of(now->text, "rows[0][0]", Axis::y) == Sizing::grow);
    now = set_sizing(now->text, "rows[0][0]", Axis::x, Sizing::hug);
    now = set_sizing(now->text, "rows[0][0]", Axis::y, Sizing::hug);
    CHECK(now && now->text == text);
    CHECK(now->did == "Height of label \"A\": its own size");
    const auto styled = set_key(text, "rows[0][0]", "style", "\"title\"");
    CHECK(styled && styled->did == "Style of label \"A\"");
    CHECK(set_key(styled->text, "rows[0][0]", "style", "")->text == text);
    // A new row beside one alone on its line takes a line of its own.
    const auto two = insert_at(text, "rows[0]", Where::after, n);
    CHECK(two && two->text.contains("}],\n    [{"));
  }

  // History: runs, what is gone, the bytes kept to, saved and read back.
  {
    History h;
    h.record("abc", "abXc", "typed", "p", "p", "rows[0][0].text#1");
    h.record("abXc", "abXYc", "typed", "p", "p", "rows[0][0].text#1");
    CHECK(h.undoes() == 1 && h.undo("abXYc")->text == "abc");
    CHECK(h.redoes() == 1 && h.redo("abc")->text == "abXYc");
    h.record("abXYc", "abXYZc", "typed", "p", "p", "rows[0][0].text#1");
    CHECK(h.undoes() == 2); // an undo between: a step of its own
    h.end_run();
    h.record("abXYZc", "bXYZc", "cut", "p", "q");
    CHECK(h.undo_words() == "cut" && h.undoes() == 3);
    CHECK(!h.undo("something else")); // not the text the step made
    CHECK(h.undoes() == 3);
    const auto back = h.undo("bXYZc");
    CHECK(back && back->select == "p" && h.redo_words() == "cut");

    History kept;
    CHECK(kept.restored(h.saved("abXYZc"), "abXYZc") && kept.undoes() == 2 &&
          kept.redoes() == 1 && kept.redo("abXYZc")->text == "bXYZc");
    CHECK(!kept.restored(h.saved("abXYZc"), "another") && kept.undoes() == 0);
    const std::string save = h.saved("abXYZc");
    CHECK(!kept.restored(save.substr(0, save.size() - 2), "abXYZc"));

    h.record("abXYZc", "new", "again");
    CHECK(h.redoes() == 0); // an edit after an undo: nothing to redo

    History small(4096);
    std::string text(200, 'a');
    for (int i = 0; i < 100; ++i) {
      std::string next = text;
      next[static_cast<std::size_t>(i)] = 'b';
      small.record(text, next, "a letter");
      text = next;
    }
    CHECK(small.bytes() <= 4096 && small.undoes() > 5 && small.undoes() < 100);
    while (auto step = small.undo(text)) {
      text = step->text;
    }
    CHECK(text.starts_with("bbbb") && text.ends_with("aaaa"));
    // A run back where it began is no step.
    History none;
    none.record("a", "ab", "typed", "", "", "r");
    none.record("ab", "a", "typed", "", "", "r");
    CHECK(none.undoes() == 0 && none.bytes() == 0);
  }

  if (failures != 0) {
    std::fprintf(stderr, "structure_test: %d failed\n", failures);
    return 1;
  }
  std::printf("structure_test: all passed\n");
  return 0;
}
