// Recheck the session at action time, including between render frames.
#pragma once
#include "game_read.hpp"
#include "local_trials.hpp"
#include "suggestion_rules.hpp"

namespace game {
inline nickel::trials::Scope PracticeScope() {
    Server endpoint{};
    const bool known=ReadServer(&endpoint);
    return nickel::trials::ScopeOf(known,endpoint.singleplayer,endpoint.address);
}
inline bool PracticeAllowed(){return PracticeScope()!=nickel::trials::Scope::Other;}
}
