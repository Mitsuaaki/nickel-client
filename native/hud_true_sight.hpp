// Feed the world's depth-tested mesh from the shared, interpolated visual-entity snapshot.
#pragma once
namespace sightui {
struct PoseRecord {
    nickel::sight::Pose pose;
    uintptr_t actor=0;
};
static std::map<uint64_t,PoseRecord> motion;
static void reset(const game::WorldFrame& scene,bool partial){
    static uint32_t serial=0;
    static uintptr_t local=0;
    static int dimension=-1;
    if(!partial||serial!=scene.worldSerial||local!=scene.actor||dimension!=scene.dimension)motion.clear();
    serial=scene.worldSerial;local=scene.actor;dimension=scene.dimension;
    for(auto at=motion.begin();at!=motion.end();){
        if(at->second.pose.stamp+400<scene.tick)at=motion.erase(at);else ++at;
    }
}
static void draw(const game::VisualEntity& e,int percent,const float* camera,game::WorldFrame& scene){
    if(!e.invisible||!e.player||!e.id||scene.quads.size()>12000||!scene.actor)return;
    const auto& a=e.minimum;const auto& b=e.maximum;
    const float x=(a[0]+b[0])*.5f,z=(a[2]+b[2])*.5f;
    if(!std::isfinite(x)||!std::isfinite(z))return;
    auto& track=motion[e.id];
    if(track.actor!=e.actor){track={};track.actor=e.actor;}
    const float swing=track.pose.update(x,z,scene.tick);
    nickel::sight::figure({x,a[1],z},b[1]-a[1],e.yaw,swing,{camera[0],camera[1],camera[2]},percent,
      [&](const nickel::sight::Face& face){
        game::WorldQuad q{};q.depth=true;
        for(int i=0;i<4;i++)std::copy_n(face.vertices[i].data(),3,q.p[i]);
        q.color[0]=.72f*face.shade;q.color[1]=.90f*face.shade;q.color[2]=face.shade;q.color[3]=face.opacity;
        scene.quads.push_back(q);
      });
}
} // namespace sightui
