// sqgui-gen end to end (squared's sqgen test, 7.0b): the build ran
// sqgui-gen on test/gen/ and compiled this with what it wrote. The keys have their types; the layouts are found by
// name, check, build, and equal the tables the C++ writer makes. Then sqgen is
// run again: on unchanged input it writes nothing, and on the wrong files in
// test/gen/bad/ and keyword/ it prints what each expected.txt holds, writes
// nothing, and fails.

#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>

#include <layouts.hpp>
#include <names.hpp>
#include <settings.hpp>

import sq.gui;
import sq.messaging;

import std;

using namespace sq::gui;
namespace fs = std::filesystem;

namespace
{

// A test fails loudly, with its line, in any build.
#define CHECK( ... )                                                                               \
    do {                                                                                           \
        if( !( __VA_ARGS__ ) ) {                                                                   \
            std::fprintf( stderr, "sqgen_test.cpp:%d: %s\n", __LINE__, #__VA_ARGS__ );             \
            std::abort();                                                                          \
        }                                                                                          \
    } while( false )

template<typename K>
using value_of = typename std::remove_cvref_t<K>::value_type;

// The keys, as names.json declares them.
static_assert( std::is_same_v<value_of<decltype( names::counter_ticks )>, std::int64_t> );
static_assert( std::is_same_v<value_of<decltype( names::settings_sound )>, bool> );
static_assert( std::is_same_v<value_of<decltype( names::settings_volume )>, double> );
static_assert( std::is_same_v<value_of<decltype( names::settings_name )>, std::string_view> );
static_assert( std::is_same_v<value_of<decltype( names::player_pos )>, std::array<float, 2>> );
static_assert( std::is_same_v<value_of<decltype( names::game_start )>, void> );
constexpr auto state_set = sq::messaging::state | sq::messaging::set;
static_assert( decltype( names::settings_sound )::verbs == state_set );
static_assert( decltype( names::file_open )::verbs == sq::messaging::do_ );
static_assert( decltype( names::item_name )::takes_uid );
static_assert( !decltype( names::counter_ticks )::takes_uid );
// A list is its rows' key (an int taking a uid) and its count.
static_assert( decltype( names::inventory )::takes_uid );
static_assert( std::is_same_v<value_of<decltype( names::inventory_count )>, std::int64_t> );
static_assert( names::inventory_count.name() == sq::messaging::Name( "inventory.count" ) );

// settings.json's keys, as constants: a mistyped one fails to compile.
static_assert( settings::sound_on == "sound.on" );
static_assert( settings::sound_volume == "sound.volume" );
static_assert( std::is_same_v<decltype( settings::sound_on ), const std::string_view> );

void layouts_found()
{
    const auto all = layouts::all();
    CHECK( all.size() == 3 );
    CHECK( all[0] == &layouts::discard );
    CHECK( all[1] == &layouts::landing );
    CHECK( all[2] == &layouts::settings );
    for( const Layout *layout : all ) {
        CHECK( layouts::find( layout->name() ) == layout );
        CHECK( check( *layout ).ok() );
    }
    CHECK( layouts::find( "nothing" ) == nullptr && layouts::find( "" ) == nullptr );
    CHECK( layouts::discard.kind() == LayoutKind::pane );
    // A pane's place and modal, from its file; a screen has the defaults.
    CHECK( layouts::discard.pane() == PaneShape{ PanePlace::bottom, true } );
    CHECK( layouts::settings.pane() == PaneShape{} );
    // names.json's C++ screens, for the Stage to check at start.
    CHECK( layouts::screens().size() == 1 && layouts::screens()[0] == "workspace" );
    CHECK( layouts::settings.kind() == LayoutKind::screen );
    CHECK( layouts::landing.text( layouts::landing.nodes()[0].text ) == "Hello \"world\"" );
    CHECK( layouts::discard.text( layouts::discard.nodes()[0].text ) == "Discard?" );
}

void settings_is_the_writers_table()
{
    std::array<LayoutNode, 32> nodes{};
    std::array<char, 1024> text{};
    std::array<float, 16> numbers{};
    LayoutWriter root( nodes, text, numbers, "settings" );
    root.add<CheckBox>( "Sound" ).bind( names::settings_sound );
    root.row();
    root.add<Slider>().fill_x().range( 0.0F, 11.0F ).step( 0.5F ).bind( names::settings_volume );
    root.row();
    root.add<TextField>().pad( 4.0F ).bind( names::settings_name );
    root.row();
    NodeWriter table = root.add<Table>();
    table.add<Button>( "Mute" ).tap( names::settings_sound, false );
    table.add<Button>( "Loud" ).tap( names::settings_volume, 11.0 );
    table.row();
    table.add<Separator>().vertical();
    table.add<ProgressBar>().range( 0.0F, 11.0F ).bind( names::settings_volume );
    root.row();
    root.add<ScrollPane>().add<Label>( "long" );
    NodeWriter stack = root.add<Stack>();
    stack.add<Image>( "white" );
    stack.add_custom( "minimap" );
    root.row();
    NodeWriter discard = root.add<Button>( "Discard" );
    discard.align( Alignment::end, Alignment::start ).tap( Navigate::open, "discard" );
    root.add<Button>( "Back" ).tap( Navigate::back );
    root.row();
    root.add_list( names::inventory ).grow().add<Label>().bind( names::item_name );
    CHECK( root.complete() );

    const Layout written = root.layout();
    const Layout &compiled = layouts::settings;
    CHECK( written.nodes().size() == compiled.nodes().size() );
    for( std::size_t i = 0; i < written.nodes().size(); ++i ) {
        CHECK( written.nodes()[i] == compiled.nodes()[i] );
    }
    CHECK( written.text() == compiled.text() );
    CHECK( written.numbers().size() == compiled.numbers().size() );
    for( std::size_t i = 0; i < written.numbers().size(); ++i ) {
        CHECK( written.numbers()[i] == compiled.numbers()[i] );
    }

    // And it builds: the skin has no drawable "white", the first thing short.
    Table built;
    const LayoutCheck short_of{ LayoutProblem::unknown_drawable, 11 };
    CHECK( instantiate( compiled, built, Skin() ) == short_of );
    CHECK( built.child_count() == 9 );
    CHECK( compiled.nodes()[15].type == NodeType::list && compiled.nodes()[16].row_uid );
}

/// Run sqgen with `arguments`; its exit status, and what it printed.
int run( const std::string &arguments, std::string &printed )
{
    const std::string command = std::string( SQGEN_PATH ) + " " + arguments + " 2>&1";
    FILE *pipe = popen( command.c_str(), "r" );
    CHECK( pipe != nullptr );
    std::array<char, 512> buffer{};
    printed.clear();
    while( std::fgets( buffer.data(), static_cast<int>( buffer.size() ), pipe ) != nullptr ) {
        printed += buffer.data();
    }
    const int status = pclose( pipe );
    return WIFEXITED( status ) ? WEXITSTATUS( status ) : -1;
}

/// A file's whole text.
std::string text_of( const fs::path &path )
{
    std::ifstream in( path, std::ios::binary );
    CHECK( in.is_open() );
    return { std::istreambuf_iterator<char>( in ), std::istreambuf_iterator<char>() };
}

/// Run sqgui-gen on the wrong files in test/gen/`name`/; it prints exactly what
/// their expected.txt holds, writes nothing, and fails.
void refuses( const fs::path &home, const std::string &name, bool layouts )
{
    const fs::path wrong = fs::path( SQGEN_FIXTURE ) / name;
    std::string arguments = "--names " + ( wrong / "names.json" ).string();
    if( layouts ) {
        arguments += " --layouts " + ( wrong / "layouts" ).string();
    }
    arguments += " --out " + ( home / "out" ).string();
    std::string printed;
    CHECK( run( arguments, printed ) == 1 );
    const std::string expected = text_of( wrong / "expected.txt" );
    if( printed != expected ) {
        std::fprintf( stderr, "sqgen on %s printed:\n%s", name.c_str(), printed.c_str() );
    }
    CHECK( printed == expected );
    CHECK( !fs::exists( home / "out" ) );
}

void runs_again()
{
    const char *tmp = std::getenv( "TMPDIR" );
    std::string place = std::string( tmp != nullptr ? tmp : "/tmp" ) + "/sqgen_test_XXXXXX";
    CHECK( mkdtemp( place.data() ) != nullptr );
    const fs::path home( place );
    const fs::path fixture( SQGEN_FIXTURE );
    std::string good = "--names " + ( fixture / "names.json" ).string();
    good += " --layouts " + ( fixture / "layouts" ).string();
    good += " --out " + ( home / "gen" ).string();

    // Unchanged input: the second run writes nothing, so nothing rebuilds.
    std::string printed;
    CHECK( run( good, printed ) == 0 );
    CHECK( printed.find( "11 keys, 3 layouts; 3 files changed" ) != std::string::npos );
    CHECK( run( good, printed ) == 0 );
    CHECK( printed.find( "0 files changed" ) != std::string::npos );

    // Wrong input: every problem, one line each; nothing written; exit 1.
    refuses( home, "bad", true );
    refuses( home, "keyword", false ); // a name that becomes a keyword

    // A file or directory that is not there.
    const std::string out = " --out " + ( home / "out" ).string();
    CHECK( run( "--names " + ( home / "none.json" ).string() + out, printed ) == 1 );
    CHECK( printed.ends_with( "none.json could not be read\n" ) );
    CHECK( run( "--layouts " + ( home / "none" ).string() + out, printed ) == 1 );
    CHECK( printed.ends_with( "none is not a directory\n" ) );
    CHECK( !fs::exists( home / "out" ) );

    CHECK( run( "--layouts x", printed ) == 2 ); // no --out

    // An --out that cannot be made: said, exit 1, no exception.
    const std::string blocked = ( home / "file" ).string();
    std::ofstream( blocked ) << "a file, not a folder";
    CHECK( run( "--names " + ( fixture / "names.json" ).string() + " --out " + blocked + "/gen", printed ) == 1 );
    CHECK( printed.find( "could not make" ) != std::string::npos );

    // settings.json: its keys as constants; the old "sections" read the same;
    // a key that is no C++ name, or two that make one name, is refused.
    const fs::path cards = home / "cards.json";
    std::ofstream( cards ) << R"({"sections": [{"title": "Code", "entries": [
        {"type": "number", "key": "code.tab_width", "label": "Tab width", "describe": "Columns"},
        {"type": "action", "label": "Clear"}]}]})";
    CHECK( run( "--settings " + cards.string() + " --out " + ( home / "keys" ).string(), printed ) == 0 );
    CHECK( printed.find( "0 keys, 0 layouts, 1 setting; 4 files changed" ) != std::string::npos );
    const std::string keys = text_of( home / "keys" / "settings.hpp" );
    CHECK( keys.find( "/// Tab width (number): Columns\n"
                      "inline constexpr std::string_view code_tab_width{ \"code.tab_width\" };" ) !=
           std::string::npos );
    const fs::path clash = home / "clash.json";
    std::ofstream( clash ) << R"({"cards": [{"title": "A", "entries": [
        {"type": "toggle", "key": "a.b"}, {"type": "toggle", "key": "a_b"},
        {"type": "toggle", "key": "a-b"}, {"type": "toggle", "key": "2d.on"}]}]})";
    CHECK( run( "--settings " + clash.string() + out, printed ) == 1 );
    const std::string said = clash.string();
    CHECK( printed == "sqgen: " + said + ": \"a_b\": becomes settings::a_b, as \"a.b\" does: rename one\n" +
                          "sqgen: " + said + ": \"a-b\": has a character a C++ name cannot (letters, digits, _ and . only)\n" +
                          "sqgen: " + said + ": \"2d.on\": starts with a digit: not a C++ name\n" +
                          "sqgen: 3 problems; nothing written\n" );
    CHECK( !fs::exists( home / "out" ) );
    CHECK( run( "--settings " + ( home / "none.json" ).string() + out, printed ) == 1 );
    CHECK( printed.ends_with( "none.json: could not be read\nsqgen: 1 problem; nothing written\n" ) );

    // A button's icon (squared-core 1.9.0): written after row_uid, as
    // declared. Not in test/gen, the gate's fixture: sqgen had no icons.
    const fs::path icons = home / "icons";
    fs::create_directories( icons / "layouts" );
    std::ofstream( icons / "layouts" / "tools.json" )
        << R"({ "rows": [ [ { "type": "button", "text": "Edit", "icon": "md-pencil" } ] ] })";
    CHECK( run( "--layouts " + ( icons / "layouts" ).string() + " --out " + ( icons / "gen" ).string(), printed ) == 0 );
    const std::string written = text_of( icons / "gen" / "layouts.cpp" );
    CHECK( written.find( ".icon = " ) != std::string::npos );
    CHECK( written.find( "md-pencil" ) != std::string::npos );

    // A pane's fit, close and title (squared-core 1.15.0; sqgen dropped fit):
    // after place and modal, as far as the last one set. Not in test/gen
    // either: sqgen wrote place and modal only.
    const fs::path panes = home / "panes";
    fs::create_directories( panes / "layouts" );
    std::ofstream( panes / "layouts" / "frames.json" )
        << R"({ "kind": "pane", "place": "right", "fit": true, "title": "Animation", "close": true, )"
        << R"("rows": [ [ { "type": "label", "text": "Frame 1" } ] ] })";
    std::ofstream( panes / "layouts" / "narrow.json" )
        << R"({ "kind": "pane", "place": "left", "fit": true, "rows": [ [ { "type": "label", "text": "A" } ] ] })";
    CHECK( run( "--layouts " + ( panes / "layouts" ).string() + " --out " + ( panes / "gen" ).string(), printed ) == 0 );
    const std::string shapes = text_of( panes / "gen" / "layouts.cpp" );
    CHECK( shapes.find( "Animation" ) != std::string::npos ); // the title, in the text
    CHECK( shapes.find( "sq::gui::PaneShape{ sq::gui::PanePlace::right, false, true, true, " ) != std::string::npos );
    CHECK( shapes.find( "sq::gui::PaneShape{ sq::gui::PanePlace::left, false, true }" ) != std::string::npos );

    // A node's extras (squared 1.35.0): a screen's tooltip, its table and the
    // Layout given it after an empty pane shape. Not in the gate's fixture:
    // the reference sqgen has no tooltips.
    const fs::path tips = home / "tips";
    fs::create_directories( tips / "layouts" );
    std::ofstream( tips / "layouts" / "tips.json" )
        << R"({ "rows": [ [ { "type": "button", "text": "Quit", "tooltip": "Ends the app" } ] ] })";
    CHECK( run( "--layouts " + ( tips / "layouts" ).string() + " --out " + ( tips / "gen" ).string(), printed ) == 0 );
    const std::string extras = text_of( tips / "gen" / "layouts.cpp" );
    CHECK( extras.find( "Ends the app" ) != std::string::npos ); // the words, in the text
    CHECK( extras.find( "constexpr sq::gui::NodeExtra tips_extras[] = {" ) != std::string::npos );
    CHECK( extras.find( ", sq::gui::NodeKey::tooltip }," ) != std::string::npos );
    CHECK( extras.find( ", {}, {}, tips_extras };" ) != std::string::npos );

    // A node's cell per width class ("when", squared 1.36.0): the rules'
    // table, and the Layout given it after the extras (none here: {}).
    const fs::path classes = home / "classes";
    fs::create_directories( classes / "layouts" );
    std::ofstream( classes / "layouts" / "wide.json" )
        << R"({ "rows": [ [ { "type": "label", "text": "Side", "when": { "compact": { "hidden": true } } } ] ] })";
    CHECK( run( "--layouts " + ( classes / "layouts" ).string() + " --out " + ( classes / "gen" ).string(), printed ) == 0 );
    const std::string rules = text_of( classes / "gen" / "layouts.cpp" );
    CHECK( rules.find( "constexpr sq::gui::ClassRule wide_rules[] = {" ) != std::string::npos );
    CHECK( rules.find( ".width = sq::gui::WidthClass::compact, .set = 64," ) != std::string::npos );
    CHECK( rules.find( ".hidden = true }," ) != std::string::npos );
    CHECK( rules.find( ", {}, {}, {}, wide_rules };" ) != std::string::npos );
    fs::remove_all( home );
}

} // namespace

int main()
{
    layouts_found();
    settings_is_the_writers_table();
    runs_again();
    std::printf( "gen_test: ok\n" );
    return 0;
}
