// sqgui.reading: an app's names.json and layout files, read and checked as
// the build does (sqgui-gen) and as the editor shows them (sqgui): one
// reader, so the editor's problems are the build's, word for word.
//
// The reading is squared's: sq::gui::LayoutBook reads names.json (each
// name's C++ identifier checked), every layout file's name and kind, and
// compiles and checks each, as sqIDE's editor does too. What is here is
// what sqgui's own commands add to it.

export module sqgui.reading;

import sq.data;
import sq.gui;
import std;

export namespace sqgui
{

namespace fs = std::filesystem;
using sq::gui::FileProblems;

/// One layout, compiled into storage of its own: what sqgui-gen writes out.
using Compiled = sq::gui::LayoutTable;

/// "s" for a count other than one.
[[nodiscard]] std::string_view plural( std::size_t count ) noexcept
{
    if( count == 1 ) {
        return "";
    }
    return "s";
}

[[nodiscard]] std::optional<std::string> read_file( const fs::path &path )
{
    std::ifstream in( path, std::ios::binary );
    if( !in ) {
        return std::nullopt;
    }
    return std::string( std::istreambuf_iterator<char>( in ), std::istreambuf_iterator<char>() );
}

/// A layout file read as far as its kind: its name and kind, and its JSON,
/// in the book that read it (valid while the book lives and is not read again).
struct Read
{
  struct Head {
    std::string name;
    sq::gui::LayoutKind kind = sq::gui::LayoutKind::screen;
  };
  Head layout;
  const sq::data::JsonValue &root;
};

/// Every layout `book` read, in its order (sorted by name).
[[nodiscard]] std::vector<Read> reads_of(const sq::gui::LayoutBook &book) {
  std::vector<Read> out;
  out.reserve(book.size());
  for (std::size_t i = 0; i < book.size(); ++i) {
    out.push_back(Read{{book.name(i), book.kind(i)}, book.root(i)});
  }
  return out;
}

} // namespace sqgui
