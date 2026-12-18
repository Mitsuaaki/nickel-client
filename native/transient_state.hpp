// Restore transient state during normal returns and /EHa unwinding.
#pragma once
#include <atomic>
#include <cstdint>
#include <utility>
namespace nickel {
template<class Restore> struct RestoreScope {
    Restore restore;
    explicit RestoreScope(Restore fn) : restore(std::move(fn)) {}
    RestoreScope(const RestoreScope&) = delete;
    ~RestoreScope() noexcept { restore(); }
};

// A delayed completion event may belong to a previous, timed out submission.
template<class Completed, class Wait>
bool WaitForSubmission(uint64_t target, Completed completed, Wait wait) {
    if (!target || completed() >= target) return true;
    return wait() && completed() >= target;
}
}
