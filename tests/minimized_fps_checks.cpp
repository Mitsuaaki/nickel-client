// Simulate frame durations, oversleep and window restoration without changing the desktop.
#include "minimized_fps.hpp"
#include <cstdio>
using namespace std::chrono;
#define CHECK(condition) do{if(!(condition)){std::printf("Failed at %d: %s\n",__LINE__,#condition);return 1;}}while(false)
int main(){
    nickel::render::BackgroundPacer pacer;
    steady_clock::time_point t{};
    bool iconic=false,focused=true;
    int calls=0;
    milliseconds jitter{};
    auto present=[&](int limit,bool restore=false){
        const auto start=t;
        pacer.pace(limit,[&]{return nickel::render::inBackground(iconic,focused);},[&]{return t;},[&](auto delay){
            ++calls;t+=delay+jitter;
            if(restore){iconic=false;focused=true;}
        });
        return t-start;
    };
    CHECK(present(10)==0ms&&present(10)==0ms);
    focused=false;
    CHECK(present(10)==0ms&&present(10)==100ms);
    iconic=true;
    CHECK(present(10)==100ms);
    iconic=false;
    CHECK(present(10)==100ms);
    CHECK(present(10,true)==12ms&&present(10)==0ms);
    calls=0;
    iconic=true;
    CHECK(present(10)==0ms&&calls==0);
    t+=23ms;CHECK(present(10)==77ms);
    t+=175ms;CHECK(present(10)==0ms&&present(10)==100ms);
    CHECK(present(1)==0ms&&present(1,true)==12ms);
    CHECK(!iconic&&present(1)==0ms);
    iconic=true;
    CHECK(present(20)==0ms&&present(20)==50ms);
    CHECK(present(0)==0ms&&present(0)==0ms);
    CHECK(present(10)==0ms);
    jitter=1ms;
    const auto start=t;
    for(int i=0;i<20;++i)present(10);
    CHECK(t-start>=2s&&t-start<=2001ms);
    jitter=0ms;
    CHECK(present(60)==0ms&&present(60)==duration_cast<steady_clock::duration>(1s)/60);
    return 0;
}
