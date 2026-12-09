// World Seed rules (native/world_seed_rules.hpp) without the game: seeds written as signed 64-bit numbers, a server's 0
// read as a hidden seed while a world of your own may have seed 0, and the hidden return buffer contract of the game's
// getter.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

#include "world_seed_rules.hpp"

namespace {

using namespace nickel::seed;

int failed = 0;

void Check(bool ok, const char* what) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) {
        ++failed;
    }
}

Result Read(uint64_t raw, bool server) {
    Result r;
    r.status = Status::Read;
    r.raw = raw;
    r.server = server;
    return r;
}

}  // namespace

int main() {
    // Written as the game's world settings show them: signed 64-bit.
    Check(SeedText(0) == "0", "seed 0");
    Check(SeedText(1234567890123456789ull) == "1234567890123456789", "large positive seed");
    Check(SeedText(~0ull) == "-1", "all bits set is -1");
    Check(SeedText(0x8000000000000000ull) == "-9223372036854775808", "smallest seed");
    Check(SeedText(static_cast<uint64_t>(static_cast<int64_t>(-1813121734))) == "-1813121734",
          "an older world's 32-bit seed, sign-extended by the game, keeps its sign");

    // Hidden seeds: only a server's 0.
    Check(Hidden(Read(0, true)), "a server's 0 is a hidden seed");
    Check(!Shown(Read(0, true)), "a hidden seed is not shown or copied");
    Check(!Hidden(Read(0, false)) && Shown(Read(0, false)), "a world of your own can have seed 0");
    Check(Shown(Read(42, true)), "a server's other value is shown");

    // Nothing to show unless the read finished.
    for (Status s : {Status::Reading, Status::NoWorld, Status::Unsupported, Status::Failed}) {
        Result r;
        r.status = s;
        r.raw = 42;
        Check(!Shown(r) && !Hidden(r), "no seed shown before or without a read");
    }

    // One line for every outcome, and different lines for a server and a world of your own.
    const Status all[] = {Status::Reading, Status::NoWorld, Status::Unsupported, Status::Failed};
    for (Status s : all) {
        Result r;
        r.status = s;
        Check(Explain(r) && *Explain(r), "every outcome is explained");
    }
    Check(std::strcmp(Explain(Read(5, true)), Explain(Read(5, false))) != 0, "a server's seed is marked as sent by it");
    Check(std::strcmp(Explain(Read(0, true)), Explain(Read(5, true))) != 0, "a hidden seed has its own line");

    // The getter returns the buffer it was given; anything else is refused.
    uint64_t buffer = 0, other = 0;
    Check(ReturnedBuffer(&buffer, &buffer), "the buffer given back is accepted");
    Check(!ReturnedBuffer(nullptr, &buffer), "a null return is refused");
    Check(!ReturnedBuffer(&other, &buffer), "another address is refused");

    std::printf(failed ? "%d failed\n" : "all passed\n", failed);
    return failed ? 1 : 0;
}
