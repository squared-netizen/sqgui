// The terminal face (src/face.cppm) on the test app, test/gen/, through
// squared-tui's test bench: drawn into an emulated terminal, driven by keys,
// and read back as the text each row shows. No terminal is opened.

#include <stdio.h> // stderr
#include <stdlib.h> // getenv
#include <unistd.h> // getpid

import sq.tui;
import sqgui.app;
import sqgui.face;
import std;

namespace
{

int failures = 0;

void check( bool ok, std::string_view what, int line )
{
    if( !ok ) {
        std::println( stderr, "face_test.cpp:{}: {}", line, what );
        ++failures;
    }
}
#define CHECK( ... ) check( ( __VA_ARGS__ ), #__VA_ARGS__, __LINE__ )

/// Every row the emulator shows, joined: what a person would read.
std::string shown( sq::tui::Test &bench )
{
    std::string out;
    for( std::uint16_t y = 0; y < bench.screen().rows(); ++y ) {
        out += bench.text( 0, y ) + "\n";
    }
    return out;
}

void draw( const sqgui::Face &face, sq::tui::Test &bench )
{
    face.draw( bench.screen() );
    bench.show();
}

sq::tui::Key named( sq::tui::KeyName name )
{
    sq::tui::Key key;
    key.name = name;
    return key;
}

sq::tui::Key character( char32_t c )
{
    sq::tui::Key key;
    key.character = c;
    return key;
}

} // namespace

int main()
{
    sqgui::Files files;
    files.names = std::string( FIXTURE ) + "/names.json";
    files.layouts = std::string( FIXTURE ) + "/layouts";
    const sqgui::App app = sqgui::read_app( files );
    CHECK( app.problems.empty() );

    sqgui::Face face( app );
    sq::tui::Test bench( 100, 30 );
    draw( face, bench );
    std::string text = shown( bench );
    // The list, the first layout (discard: a pane) in the preview, the help line.
    CHECK( text.find( "layouts" ) != std::string::npos );
    CHECK( text.find( "discard (pane)" ) != std::string::npos );
    CHECK( text.find( "[ No ]" ) != std::string::npos );
    CHECK( text.find( "q: quit" ) != std::string::npos );

    // Down twice: settings, its controls drawn in cells.
    CHECK( face.key( named( sq::tui::KeyName::down ) ) );
    CHECK( face.key( character( 'j' ) ) );
    CHECK( face.layout_index() == 2 );
    draw( face, bench );
    text = shown( bench );
    CHECK( text.find( "settings (screen)" ) != std::string::npos );
    CHECK( text.find( "[x] Sound" ) != std::string::npos );
    CHECK( text.find( "<-------o------->" ) != std::string::npos ); // the slider
    CHECK( text.find( "[ Mute ]" ) != std::string::npos );           // inside a nested table
    if( std::getenv( "FACE_TEST_SHOW" ) != nullptr ) {
        std::print( "{}", text ); // what it looks like: FACE_TEST_SHOW=1 build/test/face_test
    }
    CHECK( text.find( "<item.name>" ) != std::string::npos );        // a list's row, bound
    CHECK( text.find( "{white}" ) != std::string::npos );            // a stack: its first, an image
    CHECK( text.find( "(+1 stacked)" ) != std::string::npos );       // and how many more

    // Tab: the outline; the node's keys on the status line.
    CHECK( face.key( named( sq::tui::KeyName::tab ) ) );
    CHECK( face.outline_focused() );
    CHECK( face.key( named( sq::tui::KeyName::down ) ) );
    draw( face, bench );
    text = shown( bench );
    CHECK( text.find( "rows[1][0]  slider  bind=\"settings.volume\"" ) != std::string::npos );

    // Enter on a node with a telegram tap: shown, sent nowhere.
    CHECK( face.key( named( sq::tui::KeyName::home ) ) );
    for( int i = 0; i < 4; ++i ) {
        CHECK( face.key( named( sq::tui::KeyName::down ) ) ); // rows[3][0].rows[0][0]: Mute
    }
    CHECK( face.key( named( sq::tui::KeyName::enter ) ) );
    draw( face, bench );
    CHECK( shown( bench ).find( "tap: set settings.sound false" ) != std::string::npos );

    // Back on landing, enter on "push settings" follows it; b comes back.
    CHECK( face.key( named( sq::tui::KeyName::tab ) ) ); // to the list
    CHECK( face.key( named( sq::tui::KeyName::up ) ) );   // landing
    CHECK( face.layout_index() == 1 );
    CHECK( face.key( named( sq::tui::KeyName::enter ) ) ); // into its outline
    CHECK( face.key( named( sq::tui::KeyName::end ) ) );   // the last node
    // landing's nodes: label, two labels, Settings, Play, Open, a space, Work, Quit.
    CHECK( face.key( named( sq::tui::KeyName::home ) ) );
    for( int i = 0; i < 3; ++i ) {
        CHECK( face.key( named( sq::tui::KeyName::down ) ) );
    }
    CHECK( face.key( named( sq::tui::KeyName::enter ) ) ); // push settings
    CHECK( face.layout_index() == 2 );
    CHECK( face.key( character( 'b' ) ) );
    CHECK( face.layout_index() == 1 );

    // replace workspace: a C++ screen, said so. Back on landing the outline
    // starts again at its first node; Work is the eighth.
    for( int i = 0; i < 7; ++i ) {
        CHECK( face.key( named( sq::tui::KeyName::down ) ) );
    }
    CHECK( face.key( named( sq::tui::KeyName::enter ) ) );
    draw( face, bench );
    CHECK( shown( bench ).find( "workspace is a C++ screen" ) != std::string::npos );

    // A small terminal says so; q quits.
    sq::tui::Test small( 20, 5 );
    draw( face, small );
    CHECK( shown( small ).find( "too small" ) != std::string::npos );
    CHECK( !face.key( character( 'q' ) ) );

    // A choice (squared-core 1.10.0): its first item and an arrow; bound,
    // its address. In a scratch app: test/gen stays one the old sqgen reads.
    {
        const std::filesystem::path place =
            std::filesystem::temp_directory_path() / ( "face_test_" + std::to_string( ::getpid() ) );
        std::filesystem::create_directories( place / "layouts" );
        std::ofstream( place / "names.json" )
            << R"({ "names": { "skin.look": { "type": "text", "verbs": ["state", "set"] } } })";
        std::ofstream( place / "layouts" / "looks.json" )
            << R"({ "rows": [ [ { "type": "choice", "items": ["Dark", "Light"] } ],
                             [ { "type": "choice", "items": ["Dark", "Light"], "bind": "skin.look" } ],
                             [ { "type": "number_field", "min": 2, "max": 9 } ],
                             [ { "type": "help", "text": "Dark or light." } ] ] })";
        sqgui::Files scratch;
        scratch.names = ( place / "names.json" ).string();
        scratch.layouts = ( place / "layouts" ).string();
        const sqgui::App looks = sqgui::read_app( scratch );
        CHECK( looks.problems.empty() );
        sqgui::Face chooser( looks );
        sq::tui::Test wide( 100, 30 );
        draw( chooser, wide );
        const std::string drawn = shown( wide );
        CHECK( drawn.find( "[Dark v]" ) != std::string::npos );
        CHECK( drawn.find( "[<skin.look> v]" ) != std::string::npos );
        CHECK( drawn.find( "[- 2 +]" ) != std::string::npos ); // a number field (1.12.0)
        CHECK( drawn.find( "(?)" ) != std::string::npos ); // a help marker (1.13.0)
        std::filesystem::remove_all( place );
    }

    // The nodes of squared 1.23.0: a flow along its row, tabs' titles at the
    // bottom (the first shown), a closed drawer only its tag, over a stack's first.
    {
        sqgui::Files later;
        later.names = std::string( FIXTURE ) + "/../face/names.json";
        later.layouts = std::string( FIXTURE ) + "/../face/layouts";
        const sqgui::App tools = sqgui::read_app( later );
        CHECK( tools.problems.empty() );
        sqgui::Face shown_tools( tools );
        draw( shown_tools, bench );
        const std::string t = shown( bench );
        if( std::getenv( "FACE_TEST_SHOW" ) != nullptr ) {
            std::print( "{}", t );
        }
        CHECK( t.find( "[ Pen ]" ) != std::string::npos && t.find( "[ Fill ]" ) != std::string::npos );
        CHECK( t.find( "│ the tree" ) != std::string::npos && t.find( "│ the model" ) == std::string::npos );
        CHECK( t.find( "[Tree]  Model" ) != std::string::npos );
        CHECK( t.find( "│ work" ) != std::string::npos && t.find( "stacked" ) == std::string::npos );
    }

    if( failures != 0 ) {
        std::println( stderr, "face_test: {} failed", failures );
        return 1;
    }
    std::println( "face_test: ok" );
    return 0;
}
