// Translucent player geometry at the current render position, with a distance-driven walk cycle.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace nickel::sight {
inline bool partial(int percent){return percent>0&&percent<100;}
inline bool showModel(bool player,bool playersOnly,int percent){
    return player?percent>=100:!playersOnly;
}
struct Pose {
    float x=0,z=0,phase=0,weight=0;
    uint64_t stamp=0;
    float update(float x1,float z1,uint64_t now){
        if(!stamp||now<stamp||now-stamp>300||std::hypot(x1-x,z1-z)>3.f){
            phase=weight=0;
        }else if(now>stamp){
            const auto dt=float(now-stamp);
            const float distance=std::hypot(x1-x,z1-z);
            phase=std::fmod(phase+distance*2.85f,6.2831853f);
            const float movement=std::min(1.f,200.f*distance/dt);
            weight+=(movement-weight)*(1.f-std::exp(-dt*.015f));
        }
        stamp=now;x=x1;z=z1;
        return .62f*std::sin(phase)*weight;
    }
};
using Point=std::array<float,3>;
struct Face {std::array<Point,4> vertices;float shade,opacity;};
// Only submit camera-facing surfaces. Rendering both halves of a transparent cuboid doubles its opacity.
template<class Emit>
void figure(Point feet,float height,float yaw,float swing,Point eye,int percent,Emit emit){
    if(!partial(percent)||!std::isfinite(height)||height<.35f||height>3.5f||!std::isfinite(yaw)||!std::isfinite(swing))return;
    for(int k=0;k<3;++k)if(!std::isfinite(feet[k])||!std::isfinite(eye[k]))return;
    const float r=yaw*.01745329252f,fx=-std::sin(r),fz=std::cos(r);
    const float vertical=height/32.f,u=std::clamp(vertical,.044f,.058f);
    const float crouch=std::clamp((1.78f-height)*2.1f,0.f,.5f);
    auto part=[&](float offset,float top,float width,float length,float depth,float tilt,float lean){
        const float cs=std::cos(tilt),sn=std::sin(tilt);
        std::array<Point,8> v{};
        for(int i=0;i<8;i++){
            const float side=(offset+(i&1?.5f:-.5f)*width)*u;
            const float dy=i&2?0.f:-length*vertical,dz=(i&4?.5f:-.5f)*depth*u;
            const float forward=lean+dy*sn+dz*cs;
            v[i]={feet[0]+side*fz+forward*fx,feet[1]+top*vertical+dy*cs-dz*sn,feet[2]-side*fx+forward*fz};
        }
        const float x=eye[0]-feet[0],z=eye[2]-feet[2],y=eye[1]-feet[1]-top*vertical;
        const float ahead=x*fx+z*fz-lean,across=x*fz-z*fx-offset*u;
        const float up=cs*y+sn*ahead,front=cs*ahead-sn*y;
        const float distances[]={-front-depth*u*.5f,front-depth*u*.5f,-across-width*u*.5f,across-width*u*.5f,up,-up-length*vertical};
        constexpr int faces[][4]={{0,2,3,1},{4,5,7,6},{0,4,6,2},{1,3,7,5},{2,6,7,3},{0,1,5,4}};
        constexpr float tint[]={.76f,.96f,.71f,.82f,1.f,.55f};
        for(int i=0;i<6;++i)if(distances[i]>0.f){
            Face f{};f.opacity=percent*.01f;f.shade=tint[i];
            for(int j=0;j<4;++j)f.vertices[j]=v[faces[i][j]];
            emit(f);
        }
    };
    const float lean=.34f*crouch;
    part(0,32,8,8,8,0,lean);
    part(0,24,8,12,4,.5f*crouch,lean);
    for(int sign:{-1,1}){
        part(sign*6.f,24,4,12,4,sign*swing-.14f,lean);
        part(sign*2.f,12,4,12,4,-sign*swing,0);
    }
}
} // namespace nickel::sight
