// Rules of Player Log: which changes of the server's player list are told.
#include "game_player_log_rules.hpp"
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

using namespace nickel::player_log;

namespace {
int failures = 0;

void Check(bool ok, const char* name) {
    if (!ok) {
        std::fprintf(stderr, "%s failed\n", name);
        ++failures;
    }
}

Players List(std::initializer_list<const char*> names) {
    Players players;
    for (const char* name : names) {
        players.push_back({Key(0, name), name});
    }
    Sort(players);
    return players;
}

// One comparison a second, as in the game. `told` collects "+name" and "-name".
struct Server {
    Watch watch;
    uint64_t ms = 1000;
    std::string told;

    void Stay(const Players& now, int seconds) {
        for (int i = 0; i < seconds; ++i, ms += 1000) {
            const Changes changes = Compare(watch, now, now.size() + 1, ms);
            for (const std::string& name : changes.joined) {
                told += "+" + name;
            }
            for (const std::string& name : changes.left) {
                told += "-" + name;
            }
        }
    }

    std::string Told() { return std::exchange(told, ""); }
};
} // namespace

int main() {
    {
        Server server;
        server.Stay(List({"Alice"}), 2);
        server.Stay(List({"Alice", "Ben"}), 10);
        Check(server.Told().empty(), "a new list is learned without a message");
        server.Stay(List({"Alice", "Ben", "Cleo"}), 1);
        Check(server.Told().empty(), "one reading is not enough");
        server.Stay(List({"Alice", "Ben", "Cleo"}), 1);
        Check(server.Told() == "+Cleo", "a join is told once");
        server.Stay(List({"Alice", "Cleo"}), 5);
        Check(server.Told() == "-Ben", "a leave is told once");
        server.Stay(List({"Alice", "Cleo", "Dora"}), 1);
        server.Stay(List({"Alice", "Cleo"}), 5);
        Check(server.Told().empty(), "an entry added and removed at once is not a player");
    }
    {
        Server server;
        server.Stay(List({"Alice", "Ben", "Cleo"}), 10);
        server.Stay({}, 3);
        server.Stay(List({"Dora", "Eli"}), 10);
        Check(server.Told().empty(), "another server, the empty list seen");
        server.Stay(List({"Fay", "Gus", "Hal"}), 10);
        Check(server.Told().empty(), "another server, the empty list missed");
        server.Stay(List({"Fay", "Gus"}), 3);
        Check(server.Told() == "-Hal", "changes are told again on the new server");
        server.Stay({}, 8);
        Check(server.Told().empty(), "an empty list can still fill again");
        server.Stay({}, 4);
        const std::string told = server.Told();
        Check(told == "-Fay-Gus" || told == "-Gus-Fay", "the last players leave together");
        server.Stay(List({"Ida"}), 3);
        Check(server.Told() == "+Ida", "a join with nobody else there");
    }
    {
        Players many;
        for (int i = 0; i < 12; ++i) {
            const std::string name = "P" + std::to_string(i);
            many.push_back({Key(0, name), name});
        }
        Sort(many);
        Server server;
        server.Stay(many, 10);
        server.Stay({}, 12);
        Check(server.Told().empty(), "another server without other players");
        server.Stay(List({"Ida"}), 3);
        server.Stay(List({"Ida", "Jon"}), 10);
        Check(server.Told() == "+Jon", "the empty server is learned");
    }
    {
        Server server;
        server.Stay(List({"Alice"}), 10);
        server.Stay({}, 12);
        Check(server.Told() == "-Alice", "the only other player leaves");
        server.Stay(List({"Alice"}), 3);
        Check(server.Told() == "+Alice", "and comes back");
        server.Stay({}, 4);
        server.Stay(List({"Bob"}), 4);
        Check(server.Told() == "+Bob-Alice", "someone else within 8 seconds");
    }
    {
        Players before = {{7, "Alice"}, {8, "Ben"}}, after = {{7, "Dora"}, {8, "Eli"}};
        Server server;
        server.Stay(before, 10);
        server.Stay(after, 10);
        Check(server.Told().empty(), "another server that uses the same ids");
    }
    if (failures == 0) {
        std::puts("player log checks passed");
    }
    return failures == 0 ? 0 : 1;
}
