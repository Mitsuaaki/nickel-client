// Check sessions, client-side profiles and pack selection without connecting to a server.
#include "local_trials.hpp"
#include "suggestion_rules.hpp"
#include "transient_state.hpp"
#include "new_file.hpp"
#include "ore_reference.hpp"
#include "local_presence.hpp"
#include "menu_fit.hpp"
#include "pack_selection.hpp"
#include "catalog/setting_access.hpp"
#include <filesystem>
#include <iostream>

// Exercise the real frame settings against several connection types without running the renderer.
namespace frame_test {
using namespace overlay;

struct FrameUi {
    bool gameplay = true;

    bool GameplayAllowed() const { return gameplay; }
};

namespace game {
struct Server {
    bool singleplayer;
    std::string address;
    unsigned port;
};

Server endpoint{};
int reads = 0;

bool ReadServer(Server* target) {
    ++reads;
    *target = endpoint;
    return true;
}
} // namespace game

std::wstring NickelDataFolder() {
    return {};
}

#include "runtime/frame_options.hpp"
} // namespace frame_test

#define CHECK(x)                                                                                                       \
    do {                                                                                                               \
        if (!(x)) {                                                                                                    \
            std::cerr << "Failed at " << __LINE__ << ": " #x "\n";                                                     \
            return 1;                                                                                                  \
        }                                                                                                              \
    } while (false)

int main(int argc, char** argv) {
    namespace fs = std::filesystem;
    using namespace nickel::practice;
    CHECK(BowExtra(0, 100, 3) == 0 && BowExtra(19, 100, 8) == 1 && BowExtra(20, 100, 10) == 0);
    CHECK(BowExtra(5, 2, 10) == 1 && BowExtra(4, 100, 3) == 2 && BowExtra(6, 0, 4) == 0);
    CHECK(Equip(false, false, 0, 1) && !Equip(true, false, 0, 1));
    CHECK(!Equip(false, false, -1, 1) && !Equip(false, false, 1, 0) && !Equip(false, true, 1, 1));

    EquipObservation observation;
    using Result = EquipObservation::Result;
    observation.Begin(1,100);
    CHECK(observation.Poll(1,200,true)==Result::Waiting);
    CHECK(observation.Poll(1,600,true)==Result::Stable);
    observation.Begin(1,100);
    CHECK(observation.Poll(1,101,true)==Result::Waiting);
    CHECK(observation.Poll(1,1200,false)==Result::Reverted);
    CHECK(observation.Poll(1,1201,false)==Result::Idle);
    observation.Begin(1,100);
    CHECK(observation.Poll(1,1200,false)==Result::Timeout);
    observation.Begin(1,100);
    CHECK(observation.Poll(2,110,true)==Result::Idle);
    bool active=false;
    try {
        nickel::RestoreScope guard([&]{active=false;});
        active=true;
        throw 1;
    } catch (int) {}
    CHECK(!active);
    uint64_t completed=4;
    CHECK(!nickel::WaitForSubmission(6,[&]{return completed;},[]{return false;}));
    CHECK(!nickel::WaitForSubmission(6,[&]{return completed;},[&]{completed=5;return true;}));
    CHECK(nickel::WaitForSubmission(6,[&]{return completed;},[&]{completed=6;return true;}));
    const auto fresh=fs::temp_directory_path()/("nickel-new-"+std::to_string(GetCurrentProcessId())+".mcstructure");
    CHECK(nickel::SaveNewFile(fresh.wstring(),"abc",3));
    CHECK(!nickel::SaveNewFile(fresh.wstring(),"xyz!",4));
    CHECK(fs::file_size(fresh)==3);
    fs::remove(fresh);

    Dwell target;
    CHECK(!target.Ready(1, 100, 250) && !target.Ready(2, 340, 250));
    CHECK(!target.Ready(2, 589, 250) && target.Ready(2, 590, 250));
    CHECK(!target.Ready(0, 600, 0) && !target.Ready(2, 610, 250) && target.Ready(2, 610, 0));
    CHECK(Turn(40, 0, 120, .1f) == 0 && Turn(40, .5f, 120, .1f) <= 9.f);
    CHECK(Turn(-10, .5f, 120, .016f) < 0 && Turn(-10, .5f, 120, .016f) > -10.f);
    CHECK(Turn(5, 1, 40, .016f) > Turn(5, 1, 400, .016f));
    float error = 90.f;
    for (int i = 0; i < 120; i++) {
        error -= Turn(error, .5f, 120, 1.f / 60.f);
        CHECK(error >= 0);
    }
    CHECK(error < .01f);

    MouseBuffer input;
    unsigned mouse = 3, other = 0;   // buttons each stream has carried
    input.Configure(30);
    input.Feed(1, 100);
    input.Feed(2, 105);
    CHECK(input.Sample(0, 109, mouse) == 1 && input.Sample(0, 109, mouse) == 1);
    CHECK(input.Sample(0, 110, other) == 0);   // a device that never clicked shows nothing
    CHECK(input.Sample(0, 128, mouse) == 1 && input.Sample(0, 129, mouse) == 0 && input.Sample(0, 140, mouse) == 0);
    input.Feed(4, 200);
    CHECK(input.Sample(2, 201, mouse) == 2);
    input.Feed(8, 202);
    CHECK(input.Sample(0, 203, mouse) == 0);
    input.Feed(15, 300);
    CHECK(input.Sample(4, 301, mouse) == 7 && input.Sample(4, 321, mouse) == 4);
    input.Feed(3, 400);
    CHECK(input.Sample(0, 431, mouse) == 0);
    input.Feed(3, 500);
    input.Reset();
    CHECK(input.Sample(0, 501, mouse) == 0);
    input.Configure(0);
    input.Feed(3, 600);
    CHECK(input.Sample(0, 601, mouse) == 0 && input.Sample(3, 602, mouse) == 3);

    using namespace nickel::ores;
    CHECK(Kind("minecraft:deepslate_diamond_ore") == 0 && Kind("diamond_block") == -1);
    CHECK(Kind("lit_deepslate_redstone_ore") == 7 && Kind("ancient_debris") == 8);
    CHECK(Kind("nether_gold_ore") == 2 && Kind("quartz_ore") == 9 && Kind("stone") == -1);
    Reference ref;
    Key ore{1234, 0, {-10, -60, 14}};
    CHECK(ref.Observe(ore, 0, true, true) == 0 && ref.entries.size() == 1);
    CHECK(ref.Observe(ore, -1, false, true) == -1 && ref.Observe(ore, -1, false, false) == 0);
    CHECK(ref.Observe({1234, 1, {-10, -60, 14}}, -1, false, false) == -1);
    CHECK(ref.Observe({1235, 0, {-10, -60, 14}}, -1, false, false) == -1);
    CHECK(ref.Observe(ore, 0, false, true, true) == 0 && ref.Observe(ore, 1, false, true, true) == -1);
    CHECK(ref.Observe(ore, -1, false, false, true) == 0);
    CHECK(ref.Observe({9999, 0, {-10, -60, 14}}, 0, false, true, true) == -1);
    CHECK(ref.Observe(ore, -1, true, false) == -1 && ref.entries.empty());
    CHECK(Distance2({-1, -1, 0}, {2, 3, 0}) == 25 && Distance2({30000000, 0, 0}, {-30000000, 0, 0}) > 24 * 24);

    using nickel::seed::Status;
    const auto hidden = SurveySeed({Status::Read, 0, true});
    const auto zero = SurveySeed({Status::Read, 0, false});
    CHECK(!hidden && zero && *zero == 0);
    CHECK(!SurveySeed({Status::Unsupported, 0, false}) && !SurveySeed({Status::Failed, 0, true}));
    CHECK(SurveySeed({Status::Read, 1234, true}) == 1234);
    Pos point{1, 2, 3};
    CHECK(ref.Marker(zero, 0, point, 2, true, true, false) == 2);
    CHECK(ref.Marker(hidden, 0, point, 4, true, true, false) == 4);
    CHECK(ref.Marker(hidden, 0, point, 4, false, false, true) == -1);
    CHECK(ref.Marker(zero, 0, point, -1, false, false, true) == 2);
    CHECK(ref.entries.size() == 1);

    const std::string alias = "qa-" + std::to_string(GetCurrentProcessId());
    CHECK(Marker(0, alias).empty() && Marker(29152, "").empty());
    {
        Presence owner;
        owner.Share(29152, alias, false);
        CHECK(!Presence::Visible(29152, alias));
        owner.Share(29152, alias, true);
        CHECK(Presence::Visible(29152, alias));
        CHECK(!Presence::Visible(29153, alias) && !Presence::Visible(29152, "different"));
        owner.Share(29153, alias, true);
        CHECK(!Presence::Visible(29152, alias));
        owner.Share(29153, alias, false);
        CHECK(!Presence::Visible(29153, alias));
        owner.Share(29152, alias, true);
    }
    CHECK(!Presence::Visible(29152, alias));

    using namespace nickel::trials;
    using namespace nickel::packs;
    CHECK(nickel::menu::WorldSeconds(0) == 21600 && nickel::menu::WorldSeconds(18000) == 0
          && nickel::menu::WorldSeconds(30000) == 43200);
    const auto offline = Session::From(false, true, "127.0.0.1", 19132);
    const auto solo = Session::From(true, true, "", 0);
    const auto lan = Session::From(true, false, "192.168.1.2", 19132);
    const auto domain = Session::From(true, false, "play.example.net", 19132);
    CHECK(!offline.joined && !offline.server && solo.joined && !solo.server);
    CHECK(lan.server && domain.server && lan.server != domain.server);
    CHECK(Session::From(true, false, "PLAY.example.NET", 19132).server == domain.server);
    CHECK(Session::From(true, false, "play.example.net", 19133).server != domain.server);
    CHECK(Session::From(true, false, "[::1]", 19132).server == Session::From(true, false, "::1", 19132).server);
    CHECK(!Session::From(true, false, "host", 65536).server && !Session::From(true, false, "", 1).server);
    {
        Presence owner;
        owner.Share(lan.server, alias, true);
        CHECK(Presence::Visible(lan.server, alias) && !Presence::Visible(domain.server, alias));
        owner.Share(domain.server, alias, true);
        CHECK(!Presence::Visible(lan.server, alias) && Presence::Visible(domain.server, alias));
    }
    {
        using namespace frame_test;
        FrameUi ui;
        auto& pause = *ModuleById("disabler");
        CHECK(!Find(pause, "include_loopback"));
        pause.enabled = true;
        ModuleById("raw_input_buffer")->enabled = true;
        const auto initial = ReadFrameOptions(0, ui, false, false);
        CHECK(!initial.guestServers && ReadFrameOptions(0, ui, false, false, true).guestServers);
        CHECK(initial.pauseLag && initial.pauseTiming && initial.pauseDelays && Input().window == 30);
        CHECK(game::reads == 0);
        ModuleById("edition_faker")->enabled = true;
        const auto edition = ReadFrameOptions(0, ui, false, false);
        CHECK(!edition.session.joined && game::reads == 0 && !Current().active);
        ModuleById("nickel_users")->enabled = true;
        ModuleById("spoofer")->enabled = true;
        for (const auto* host :
             {"", "127.0.0.1", "localhost", "::1", "192.168.1.2", "203.0.113.8", "[2001:db8::1]", "play.example.net"}) {
            game::endpoint = {!*host, host, 19132};
            auto frame = ReadFrameOptions(0, ui, false, false);
            CHECK(frame.session.joined && bool(frame.session.server) == bool(*host));
            CHECK(frame.pauseLag && frame.pauseDelays && frame.pauseTiming && Input().window == 30);
            CHECK(!Current().active && !Current().fields && Current().platform.empty() && !Current().saved);
        }
        ui.gameplay = false;
        pause.enabled = false;
        ModuleById("spoofer")->enabled = false;
        ModuleById("edition_faker")->enabled = false;
        CHECK(!ReadFrameOptions(0, ui, false, false).pauseLag && !Input().window && !Current().active);
    }

    const auto dir = fs::temp_directory_path() / ("Nickel-local-" + std::to_string(GetCurrentProcessId()));
    CHECK(fs::create_directory(dir));
    Profile p;
    const auto path = dir / "test-profile.properties";
    p.Update(offline, 15, "Android", dir.wstring(), 101);
    CHECK(!p.active && !fs::exists(path));
    p.Update(solo, 15, "Android", dir.wstring(), 102);
    CHECK(p.active && !p.saved && !fs::exists(path));
    p.Update(lan, 15, "Android", dir.wstring(), 103);
    CHECK(p.saved && fs::exists(path));
    const auto first = p.labels;
    CHECK(first.find("device=TEST-D-") != std::string::npos && first.find("platform=Android") != std::string::npos);
    if (argc == 2) {
        fs::copy_file(path, argv[1], fs::copy_options::overwrite_existing);
    }
    p.Update(lan, 15, "Android", dir.wstring(), 3105);
    CHECK(p.saved && p.labels == first);
    p.Update(lan, 1, "", dir.wstring(), 3106);
    CHECK(p.labels.find("device=TEST-D-") == 0 && p.labels.find("model=") == std::string::npos
          && p.labels.find("platform=") == std::string::npos);
    p.Update(domain, 1, "", dir.wstring(), 3107);
    CHECK(p.saved && p.server == domain.server && p.generation == 4);
    p.Update(offline, 0, "", dir.wstring(), 3107);
    CHECK(!p.saved && !p.active);
    std::string raw;
    bool missing = false;
    CHECK(ReadSelection(path.wstring(), raw, missing) && raw == "version=0\n");
    Profile preview;
    preview.Update(lan, 16, "", dir.wstring(), 4000);
    const auto guest = preview.guestPreview;
    CHECK(guest.find("TEST-G-") == 0 && preview.labels.empty() && !preview.saved);
    CHECK(ReadSelection(path.wstring(), raw, missing) && raw == "version=0\n");
    preview.Update(lan, 16, "", dir.wstring(), 8000);
    CHECK(preview.guestPreview == guest);
    preview.Update(offline, 16, "", dir.wstring(), 8100);
    CHECK(!preview.active && preview.guestPreview.empty());
    preview.Update(lan, 17, "", dir.wstring(), 8200);
    CHECK(preview.guestPreview != guest && preview.saved);
    CHECK(ReadSelection(path.wstring(), raw, missing) && raw.find("TEST-G-") == std::string::npos);
    preview.Update(lan, 16, "", dir.wstring(), 8500);
    CHECK(ReadSelection(path.wstring(), raw, missing) && raw == "version=0\n");
    const auto file = (dir / "packs.json").wstring();
    Value entries;
    const std::string data =
            R"([{"pack_id":"aaaaaaaa-bbbb-cccc-dddd-eeeeeeeeeeee","subpack":"night","version":[1,2,3],"custom":true}])";
    CHECK(Selection("\xef\xbb\xbf" + data, entries) && entries.At(0)["custom"].AsBool());
    CHECK(!Selection("[{", entries) && !Selection("{}", entries));
    CHECK(!Selection("[{}]", entries) && !Selection("[{\"pack_id\":\"x\"}]", entries));
    CHECK(ReadSelection(file, raw, missing) && missing);
    CHECK(Replace(file, raw, true, data));
    CHECK(!Replace(file, raw, true, "[]"));
    CHECK(!Replace(file, "[]", false, "[]"));
    CHECK(!Replace(file, data, false, "not-json"));
    CHECK(ReadSelection(file, raw, missing) && raw == data && !missing);
    CHECK(Replace(file, raw, false, "[]"));
    CHECK(ReadSelection(file, raw, missing) && raw == "[]");
    fs::remove(file);
    fs::remove(path);
    fs::remove(dir);
    for (const auto& m : overlay::modules) {
        for (const auto& s : m.settings) {
            if (s.kind == "number" || s.kind == "range") {
                CHECK(s.minimum <= s.number && s.number <= s.maximum && s.step > 0);
            }
        }
    }
    std::cout << "Session, profile, survey, presence, pack and slider checks passed\n";
}
