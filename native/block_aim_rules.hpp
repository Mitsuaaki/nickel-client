// Score visible placement faces close to the cursor, with a small preference for the current face.
#pragma once
#include <algorithm>
#include <cmath>

namespace game::placement {
inline float angleDelta(float to,float from){return std::remainder(to-from,360.f);}
inline float score(float yaw,float pitch,float limit,float mouseX,float mouseY,bool same){
    const float distance=std::hypot(yaw,pitch);
    if(!std::isfinite(distance)||distance>limit||distance<.01f)return -1;
    const float speed=std::hypot(mouseX,mouseY);
    const float alignment=speed>.05f?std::clamp((yaw*mouseX+pitch*mouseY)/(distance*speed),-1.f,1.f):0.f;
    return distance*(same?.8f:1.f)*(1.f-.12f*alignment);
}
inline float gain(float strength,float ms,float elapsed){
    return std::clamp(strength,0.f,1.f)*(1.f-std::exp(-std::clamp(elapsed,0.f,50.f)/std::max(1.f,ms)));
}
}
