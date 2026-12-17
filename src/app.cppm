// sqgui.app: an app's layouts and names.json, found (through square, or
// where the command line says) and read through sqgui.reading; and what the
// viewer's faces ask of them: each layout's nodes with their paths, a value
// by its path, the navigation between layouts. The command line (main.cpp)
// and the terminal face (face.cppm) both read through it.

module;

#include <stdio.h> // popen: a macro-free function import std does not bring

export module sqgui.app;

import sq.data;
import sq.gui;
import sq.messaging;
import sqgui.reading;
import std;

export namespace sqgui
{

namespace fs = std::filesystem;
using sq::data::JsonValue;

[[nodiscard]] std::string json_text( const JsonValue &value, bool pretty )
{
    const auto written = sq::data::write_json( value, { .pretty = pretty } );
    return written.has_value() ? *written : std::string( "null" );
}

[[nodiscard]] std::string text_of( const JsonValue *value )
{
    const std::string *s = value != nullptr ? value->string_if() : nullptr;
    return s != nullptr ? *s : std::string();
}

// --- where the files are ----------------------------------------------------

struct Files
{
        std::string names;   // empty: none
        std::string layouts; // empty: none
        /// The app's C++, where squared_main is: sq_app/src beside sq/layouts
        /// (the workspace's shape), or the app's own src in the older shape.
        /// Empty: beside the layouts folder.
        std::string code;
};

/// square's answer: the workspace's app and layouts roles (square --json info).
[[nodiscard]] std::expected<Files, std::string> ask_square()
{
    FILE *pipe = popen( "square --json info 2>/dev/null", "r" );
    if( pipe == nullptr ) {
        return std::unexpected( "could not run square" );
    }
    std::string out;
    std::array<char, 4096> buffer{};
    while( std::size_t n = std::fread( buffer.data(), 1, buffer.size(), pipe ) ) {
        out.append( buffer.data(), n );
    }
    const int status = pclose( pipe );
    if( status != 0 || out.empty() ) {
        return std::unexpected( "square found no workspace here (or is not installed: pkg install square); "
                                "say where the files are with --app DIR" );
    }
    const auto parsed = sq::data::parse_json( out );
    if( !parsed.has_value() ) {
        return std::unexpected( "square's answer is not JSON" );
    }
    const fs::path root = text_of( parsed->find( "workspace" ) );
    const JsonValue *roles = parsed->find( "roles" );
    const std::string app = text_of( roles != nullptr ? roles->find( "app" ) : nullptr );
    std::string layouts = text_of( roles != nullptr ? roles->find( "layouts" ) : nullptr );
    if( app.empty() && layouts.empty() ) {
        return std::unexpected( "the workspace names no app or layouts role (square where app)" );
    }
    Files files;
    std::error_code error;
    // sq/layouts and sq/names.json beside it; a workspace of the older
    // shape keeps them in its app (sq_app/layouts, sq_app/names.json).
    if( layouts.empty() ) {
        layouts = fs::is_directory( root / "sq" / "layouts", error ) ? std::string( "sq/layouts" )
                                                                     : app + "/layouts";
    }
    if( fs::is_directory( root / layouts, error ) ) {
        files.layouts = ( root / layouts ).string();
    }
    for( const fs::path &names : { ( root / layouts ).parent_path() / "names.json",
                                   root / app / "names.json" } ) {
        if( fs::is_regular_file( names, error ) ) {
            files.names = names.string();
            break;
        }
    }
    if( !app.empty() && fs::is_directory( root / app / "src", error ) ) {
        files.code = ( root / app / "src" ).string();
    }
    return files;
}

// --- the app, read ----------------------------------------------------------

struct App
{
        Files files;
        sq::gui::LayoutBook book; // the reading: squared's, as the build's
        sq::gui::NameSchema schema;
        std::vector<sqgui::Read>
            layouts; // every file read as far as its kind (in book)
        std::vector<sqgui::Compiled> compiled; // each that checked
        sq::gui::FileProblems problems;
        bool names_unreadable = false;
};

[[nodiscard]] App read_app( const Files &files )
{
    App app;
    app.files = files;
    sq::gui::LayoutBook::Place place;
    place.names = files.names;
    place.layouts = files.layouts;
    app.book.read(place);
    app.names_unreadable = app.book.names_unreadable();
    app.schema = app.book.schema();
    app.compiled = app.book.compile_all();
    app.problems = app.book.problems();
    app.layouts = sqgui::reads_of(app.book);
    return app;
}

[[nodiscard]] const sqgui::Read *find_layout( const App &app, std::string_view name )
{
    for( const sqgui::Read &one : app.layouts ) {
        if( one.layout.name == name ) {
            return &one;
        }
    }
    return nullptr;
}

[[nodiscard]] const sqgui::Compiled *find_compiled( const App &app, std::string_view name )
{
    for( const sqgui::Compiled &one : app.compiled ) {
        if( one.name == name ) {
            return &one;
        }
    }
    return nullptr;
}

/// A layout's problems: those whose place is its file.
[[nodiscard]] std::size_t problems_in( const App &app, std::string_view name )
{
    const std::string file = std::string( name ) + ".json";
    std::size_t count = 0;
    for( const sq::gui::FileProblem &p : app.problems ) {
        if( p.where == file || p.where.starts_with( file + ":" ) ) {
            ++count;
        }
    }
    return count;
}

/// A value type as names.json spells it.
[[nodiscard]] std::string_view type_word( sq::messaging::ValueType type )
{
    using sq::messaging::ValueType;
    switch( type ) {
        case ValueType::none:
            return "-";
        case ValueType::boolean:
            return "bool";
        case ValueType::integer:
            return "int";
        case ValueType::number:
            return "number";
        case ValueType::vec2:
            return "vec2";
        case ValueType::vec3:
            return "vec3";
        case ValueType::vec4:
            return "vec4";
        case ValueType::text:
            return "text";
        case ValueType::uids:
            return "uids";
    }
    return "-";
}

[[nodiscard]] std::string_view kind_word( sq::gui::LayoutKind kind )
{
    return kind == sq::gui::LayoutKind::pane ? "pane" : "screen";
}

// --- walking a layout file's nodes -----------------------------------------

/// One node of a layout file: its path (rows[1][0], rows[3][0].rows[0][1],
/// rows[4][0].node), its depth, and its JSON (squared's walk, the build's paths).
using Visit = sq::gui::LayoutVisit;

[[nodiscard]] std::vector<Visit> nodes_of( const JsonValue &root )
{
  return sq::gui::layout_visits(root);
}

/// A node's keys as words: its type first, then text, bind, tap, style, the rest by name.
[[nodiscard]] std::string node_words( const JsonValue &node )
{
    static constexpr std::array<std::string_view, 4> first{ "text", "bind", "tap", "style" };
    static constexpr std::array<std::string_view, 6> inner{ "type", "rows", "node", "nodes", "row", "note" };
    std::string out = text_of( node.find( "type" ) );
    if( out.empty() ) {
        out = "label";
    }
    const auto add = [&]( std::string_view key, const JsonValue &value ) {
        out += std::format( "  {}={}", key, json_text( value, false ) );
    };
    for( std::string_view key : first ) {
        if( const JsonValue *value = node.find( key ) ) {
            add( key, *value );
        }
    }
    if( const JsonValue::Object *object = node.object_if() ) {
        for( const auto &[key, value] : *object ) {
            if( std::ranges::find( first, key ) != first.end() || std::ranges::find( inner, key ) != inner.end() ) {
                continue;
            }
            add( key, value );
        }
    }
    return out;
}

// --- a path into a layout file: rows[1][0].bind ------------------------------

[[nodiscard]] std::expected<const JsonValue *, std::string> at_path( const JsonValue &root, std::string_view path )
{
    const JsonValue *here = &root;
    std::size_t i = 0;
    while( i < path.size() ) {
        if( path[i] == '.' ) {
            ++i;
            continue;
        }
        if( path[i] == '[' ) {
            const std::size_t close = path.find( ']', i );
            if( close == std::string_view::npos ) {
                return std::unexpected( "no ] after [" );
            }
            std::size_t index = 0;
            const auto digits = path.substr( i + 1, close - i - 1 );
            const auto [end, error] = std::from_chars( digits.data(), digits.data() + digits.size(), index );
            if( error != std::errc() || end != digits.data() + digits.size() ) {
                return std::unexpected( std::format( "[{}] is not an index", digits ) );
            }
            const JsonValue::Array *array = here->array_if();
            if( array == nullptr || index >= array->size() ) {
                return std::unexpected( std::format( "{}: no [{}] there", path.substr( 0, i ), index ) );
            }
            here = &( *array )[index];
            i = close + 1;
            continue;
        }
        std::size_t end = i;
        while( end < path.size() && path[end] != '.' && path[end] != '[' ) {
            ++end;
        }
        const std::string_view key = path.substr( i, end - i );
        const JsonValue *next = here->find( key );
        if( next == nullptr ) {
            return std::unexpected( std::format( "{}: no {} there", i == 0 ? "the layout" : path.substr( 0, i - 1 ), key ) );
        }
        here = next;
        i = end;
    }
    return here;
}

// --- navigation: a tap's first word ----------------------------------------

/// A tap: the layout it is in, its first word (push, replace, open, close,
/// back, quit, do, set), what it names, and where it is.
using Edge = sq::gui::LayoutTap;

[[nodiscard]] std::vector<Edge> edges_of( const App &app )
{
  return app.book.taps();
}

using sq::gui::navigates;

} // namespace sqgui
