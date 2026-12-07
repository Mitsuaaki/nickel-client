// World Seed rules shared by the game code, the menu and tests/world_seed_checks.cpp: how a read ends, how the seed is
// written, and when a server's answer means it hides the seed. No game, no Windows.
#pragma once
#include <cstdint>
#include <string>

namespace nickel::seed {

// How a seed read ended. Reading: asked, the game thread has not answered yet.
enum class Status { Reading, Read, NoWorld, Unsupported, Failed };

struct Result {
    Status status = Status::Reading;
    uint64_t raw = 0;     // the 64 bits the game returned
    bool server = false;  // read on a remote server (the value is the one its StartGame packet sent)
};

// The game's getter returns a class, so MSVC passes a hidden return buffer and returns its address: any other address
// means the call did not follow that contract and the buffer must not be trusted.
inline bool ReturnedBuffer(const void* returned, const void* buffer) { return returned && returned == buffer; }

// Bedrock seeds are signed 64-bit numbers, written as the game's world settings show them.
inline std::string SeedText(uint64_t raw) { return std::to_string(static_cast<int64_t>(raw)); }

// Servers that hide their seed send 0. A world of your own can really have seed 0, so only a server's 0 is hidden.
inline bool Hidden(const Result& r) { return r.status == Status::Read && r.server && r.raw == 0; }

// True when there is a seed to show and copy.
inline bool Shown(const Result& r) { return r.status == Status::Read && !Hidden(r); }

// One line saying what the read gave, for the window, a notification or chat (English; the menu translates it).
inline const char* Explain(const Result& r) {
    switch (r.status) {
    case Status::Reading: return "Reading the seed...";
    case Status::NoWorld: return "Join a world to read its seed";
    case Status::Unsupported: return "Not available in this game: the function it needs is not the expected one";
    case Status::Failed: return "Stopped after an error. Join a world again to retry";
    case Status::Read: break;
    }
    if (Hidden(r)) return "This server hides its seed: it sent 0";
    return r.server ? "Sent by the server: it may not be the world's real seed" : "The seed of this world";
}

}  // namespace nickel::seed
