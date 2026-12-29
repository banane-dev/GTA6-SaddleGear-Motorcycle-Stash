#pragma once
#include "vice.hpp"

namespace fit {
// Local metres. X right, Y forward, Z up. These are starting points, also
// used when a streamed LOD has no seat bone or usable collision result.
// Keep the two bags inline with the tail even when the exhaust is asymmetric.
enum Cut { sport, street, trail, cruiser, box, tour };
struct Profile {
    uint64_t key;
    const char* name;
    float back,side,up,passenger;
    Cut cut;
};
constexpr Profile bikes[]={
    {0x303FCE14BF767611,"alvinov1",     -.62f,.245f,.302f,.14f,sport},
    {0x64C00B97DCD65192,"aphid",        -.52f,.200f,.190f,.13f,street},
    {0x94A0AD092C470C9D,"avarus",       -.58f,.270f,.170f,.18f,cruiser},
    {0x736D06980A834213,"carbonrs",     -.63f,.240f,.310f,.14f,sport},
    {0x0664E3ECEF2012C2,"cliffhanger",  -.58f,.240f,.255f,.16f,trail},
    {0xBBE573F0B7DA49A8,"double",       -.63f,.245f,.305f,.14f,sport},
    {0xC63881012176A9D4,"enduro",       -.56f,.227f,.305f,.17f,trail},
    {0x87B6C9B709DD0B2F,"esskey",       -.54f,.242f,.250f,.16f,street},
    {0xC7F646CD87F9A2F4,"fcr",          -.57f,.245f,.255f,.17f,street},
    {0x3E6C5CF47EB6609D,"lectro",       -.61f,.242f,.290f,.14f,sport},
    {0x502184DCCEADEC47,"manchez",      -.56f,.225f,.320f,.17f,trail},
    {0xA31EFFE428B7274C,"nightblade2",  -.62f,.280f,.160f,.18f,cruiser},
    {0xA4E829B7E368EF47,"nimbe",        -.49f,.284f,.215f,.10f,box},
    {0x036FE6FD0A3959A0,"pulsebike",    -.55f,.270f,.200f,.16f,cruiser},
    {0x5CC62112F58B4E42,"ragno",        -.48f,.282f,.215f,.10f,box},
    {0x10D323D555AC74DB,"sanchez",      -.55f,.228f,.310f,.17f,trail},
    {0x074C429DDE950BC5,"sfb1000",      -.734f,.250f,.330f,.115f,sport},
    {0x9E726DFFC8D22DEC,"sovereign107", -.64f,.308f,.215f,.15f,tour},
    {0xABC6A0AF403D7B74,"zombieb",      -.62f,.260f,.160f,.18f,cruiser},
};
constexpr Profile other{0,"motorcycle",-.55f,.24f,.28f,.17f,street};
constexpr const Profile& profile(uint64_t model) {
    for(const auto& p:bikes) if(model==p.key) return p;
    return other;
}
struct Geometry {
    Vector3 seat{},wheel{};
    float rear{},halfDepth=.13f,halfLength=.33f;
};
// The prop's zipper runs along local X. Raise the tail of that line and
// tuck the upper seam towards the saddle. The look parameter flattens the
// fabric (0 = fully inflated, 1 = empty) without changing the actual bag.
struct Shape {
    float drop, riseDeg, leanDeg, flatten;
    bool operator==(const Shape&) const=default;
};
constexpr Shape shape(Cut cut) {
    switch(cut) {
    case sport:   return {.148f, 8.f, 8.f, .30f};
    case trail:   return {.135f, 6.f, 6.f, .25f};
    case cruiser: return {.115f, 2.f, 5.f, .17f};
    case box:     return {.110f, 0.f, 2.f, .25f};
    case tour:    return {.115f, 2.f, 2.f, .18f};
    default:      return {.130f, 5.f, 6.f, .23f};
    }
}
struct Mount {
    float x{},y{},z{};
    Shape cloth{};
    bool operator==(const Mount&) const=default;
    Vector3 position(int i) const { return {i==0 ? -x:x,y,z}; }
    Vector3 rotation(int i) const {
        constexpr float rad=.01745329252f;
        const float side=i==0 ? -1.f:1.f;
        return {-cloth.leanDeg*rad,side*cloth.riseDeg*rad,side*90.f*rad};
    }
};
inline Mount base(const Profile& p,const Geometry& g,bool passenger) {
    Mount m{p.side,p.back,p.up,shape(p.cut)};
    const auto& seat=g.seat;
    const bool rearSeat=std::abs(seat.x)<.15f && seat.y<-.18f && seat.y>-.95f && seat.z>.04f && seat.z<.74f;
    if(rearSeat) {
        const bool sportSeat=p.cut==sport;
        const float offset=sportSeat ? .018f : (p.cut==box ? .035f:.065f);
        m.y+=std::clamp(seat.y-offset-p.back,sportSeat ? -.095f:-.090f,.060f);
        m.z+=std::clamp(seat.z-m.cloth.drop-p.up,-.055f,.055f);
    } else if(std::abs(g.wheel.x)<.15f && g.wheel.y<-.45f && g.wheel.y>-1.26f) {
        m.y+=std::clamp(g.wheel.y+.145f-p.back,-.055f,.055f);
    }
    if(passenger) {
        m.y-=p.passenger;
        m.x+=p.cut==box ? .06f:.04f;
        m.z+=.03f;
    }
    if(g.rear<-.8f && g.rear>-1.9f && g.halfLength>.20f && g.halfLength<.5f) {
        const float end=g.rear+g.halfLength-(passenger ? .115f:.055f);
        m.y=std::max(m.y,std::min(p.back+(passenger ? -.025f:.035f),end));
    }
    return m;
}
// On a narrow tail use the typical width below the seat. A couple of
// samples on a silencer used to push both bags out by up to 73 mm.
// Wide fixed panniers still need clearance at their outer faces.
inline Mount clear(Mount m,const Profile& p,float halfDepth,std::array<float,8> hits) {
    if(!(halfDepth>=.075f && halfDepth<=.215f)) halfDepth=.13f;
    for(auto& d:hits) if(!(d>.055f && d<.50f)) d=0;
    std::sort(hits.begin(),hits.end());
    if(p.cut==box || p.cut==tour) {
        if(hits[6]>0) {
            const float target=hits[6]+halfDepth+(hits[6]>.235f ? .005f:-.012f);
            m.x=std::clamp(target,m.x-.014f,.565f);
        }
    } else {
        const auto first=std::upper_bound(hits.begin(),hits.end(),0.f);
        const auto count=hits.end()-first;
        if(count>=3) {
            const float surface=first[(count-1)/2];
            // Bounds also include the loose handle. Fit the soft body to
            // the seat and allow a few millimetres of fabric contact.
            const float depth=std::clamp(halfDepth,.105f,.140f);
            const float outward=p.cut==sport ? .018f:.035f;
            m.x=std::clamp(surface+depth-.008f,m.x-.010f,m.x+outward);
        }
    }
    return m;
}
constexpr uint32_t boneId(const char* name) {
    uint32_t h=0;
    while(*name) { h+=static_cast<unsigned char>(*name++); h+=h<<10; h^=h>>6; }
    h+=h<<3; h^=h>>11; h+=h<<15;
    return h;
}
static_assert(boneId("exhaust")==0x80116E55u);
inline Vector3 bone(Vehicle v,uint32_t name) {
    int index=vh::invoke<int>(0x3893EDB145357016,v,name);
    if(index<=0 || index>=4096) return {};
    return ENTITY::local(v,vh::invoke<Vector3>(0xCB97E35A7D305AF1,v,index));
}
inline Geometry measure(Vehicle v,uint64_t model,uint64_t bag) {
    Geometry g;
    g.seat=bone(v,boneId("seat_r"));
    if(!(g.seat.y<-.18f)) g.seat=bone(v,boneId("seat_pside_r"));
    g.wheel=bone(v,boneId("wheel_r"));
    alignas(16) Vector3 lo{},hi{};
    vh::invoke<void>(0x2FAB58182347222A,model,&lo,&hi);
    g.rear=lo.y;
    lo=hi={};
    vh::invoke<void>(0x2FAB58182347222A,bag,&lo,&hi);
    const float length=(hi.x-lo.x)*.5f,depth=(hi.y-lo.y)*.5f;
    if(length>.20f && length<.50f) g.halfLength=length;
    if(depth>.075f && depth<.215f) g.halfDepth=depth;
    return g;
}
inline float surface(Vehicle bike,Vector3 from,Vector3 to) {
    const auto handle=vh::invoke<uint32_t>(0x5CE1AA79C886F927,ENTITY::world(bike,from),ENTITY::world(bike,to),2,Entity{},4);
    if(!handle) return 0;
    alignas(16) uint64_t struck[2]{};
    alignas(16) Vector3 point{},normal{};
    alignas(16) Entity hit{};
    if(vh::invoke<int>(0xAEF704E212175383,handle,struck,&point,&normal,&hit,1)!=2 ||
        uint32_t(struck[0])!=1 || hit!=bike) return 0;
    const auto local=ENTITY::local(bike,point);
    if(std::abs(local.y-from.y)>.045f || std::abs(local.z-from.z)>.045f) return 0;
    return from.x<0 ? -local.x:local.x;
}
// Sample the bike once per fit, not while cornering. The resulting transform
// is attached to the frame, never to the animated wheel or the passenger.
inline Mount solve(Vehicle v,const Profile& p,const Geometry& g,bool passenger) {
    Mount m=base(p,g,passenger);
    std::array<float,8> hits{};
    int i=0;
    for(float side:{-.78f,.78f}) for(float dy:{-.125f,.095f}) for(float dz:{-.055f,.045f})
        hits[i++]=surface(v,{side,m.y+dy,m.z+dz},{0,m.y+dy,m.z+dz});
    return clear(m,p,g.halfDepth,hits);
}
}
