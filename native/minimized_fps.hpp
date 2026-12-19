// Pace background frames on a monotonic clock, independently of VSync.
#pragma once
#include <algorithm>
#include <chrono>

namespace nickel::render {
constexpr bool inBackground(bool minimized,bool foreground){
    return minimized||!foreground;
}

class BackgroundPacer {
    using Clock=std::chrono::steady_clock;
    Clock::time_point next{};
    int rate=0;
public:
    // Recheck focus on each short sleep, even with a one-second frame interval.
    template<class Background,class Now,class SleepFor>
    void pace(int fps,Background background,Now now,SleepFor sleepFor){
        using namespace std::chrono;
        if(fps<=0||!background()){rate=0;return;}
        fps=std::min(fps,60);
        const auto period=duration_cast<Clock::duration>(seconds(1))/fps;
        auto current=now();
        if(rate!=fps||current>=next){
            rate=fps;next=current+period;return;
        }
        while(current<next){
            sleepFor(std::min(next-current,duration_cast<Clock::duration>(milliseconds(12))));
            if(!background()){rate=0;return;}
            current=now();
        }
        // Absorb timer jitter but do not build a backlog after a stall.
        next+=period;
        if(next<=current)next=current+period;
    }
};
} // namespace nickel::render
