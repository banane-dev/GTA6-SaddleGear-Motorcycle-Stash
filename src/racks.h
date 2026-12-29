// Render-only copies of prop_am_con_bag_player_duffle_01a. There is never
// an inventory link on these objects, including after an Insert reload.
#pragma once
namespace racks {
constexpr uint64_t kBagModel=0xCC8B2EC5037E818D,kDeleteEntity=0x42E65B68B32C7387;
constexpr uint64_t kAttached=0x6B68FAC1EAB5C3AD,kAttach=0x54F86920946442C7;
constexpr uint64_t kLook=0x95D8CC32BFAFCE0B;
constexpr uint32_t kEffect=770636509,kFill=1812207888;
constexpr float range=54.f;
using Slots=std::array<Guid,2>;
struct Side {
    Object prop{};
    Guid id{};
    uint64_t retry{};
    unsigned attempts{};
};
struct Pair {
    Vehicle bike{};
    uint64_t model{};
    Side sides[2]{};
    bool measured{},two{};
    fit::Mount pose{};
    uint64_t lastGood{},lastFit{};
};
Pair records[32];
bool changed{};
constexpr char kept[]="SADDLEGEAR_OBJECTS";
void recordObjects() {
    if(!changed) return;
    char data[5500]{};
    size_t cursor=0;
    for(const auto& r:records) for(const auto& s:r.sides) if(s.prop.valid())
        cursor+=std::snprintf(data+cursor,sizeof(data)-cursor,"%llx %llx %llx %llx ",r.bike.a,r.bike.b,s.prop.a,s.prop.b);
    SetEnvironmentVariableA(kept,cursor ? data:nullptr);
    changed=false;
}
bool ours(Object prop) {
    if(!ENTITY::DOES_ENTITY_EXIST(prop) || ENTITY::key(prop)!=kBagModel) return false;
    alignas(16) Guid link{};
    alignas(16) int inv[4]{};
    vh::invoke<void>(kItemOnEntity,prop,inv,&link);
    return !link.valid();
}
void remove(Object prop,Vehicle bike) {
    if(!ours(prop)) return;
    const auto parent=vh::invoke<Entity>(0x75A99B7EA928EC77,prop);
    if(parent.valid() && parent!=bike) return;
    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(prop,TRUE,TRUE);
    alignas(16) Entity ref[2]{prop,{}};
    vh::invoke<void>(kDeleteEntity,ref);
}
void afterReload() {
    char data[5500]{};
    const auto size=GetEnvironmentVariableA(kept,data,sizeof data);
    if(!size || size>=sizeof data) return;
    const char* p=data;
    for(unsigned i=0;i<64 && *p;++i) {
        Vehicle v{};
        Object o{};
        for(auto* value:{&v.a,&v.b,&o.a,&o.b}) {
            auto [end,error]=std::from_chars(p,data+size,*value,16);
            if(error!=std::errc{} || end>=data+size || *end!=' ') return;
            p=end+1;
        }
        if(v.valid() && o.valid()) remove(o,v);
    }
    SetEnvironmentVariableA(kept,nullptr);
}
void clear(Pair& r) {
    for(auto& side:r.sides) if(side.prop.valid()) { remove(side.prop,r.bike); changed=true; }
    r={};
}
void clearAll() {
    for(auto& r:records) if(r.bike.valid()) clear(r);
    recordObjects();
}
// A personal bike can have a live inventory even when the original
// registration link is back. Prefer its physical storage over the link.
bool slots(Vehicle bike,Slots& out) {
    out={};
    Item trunk{},root{};
    int inv{};
    if(!physicalStore(bike,inv,root,trunk) && !storeOf(bike,inv,trunk)) return false;
    if(trunk.children>settings.stashSize) return false;
    alignas(16) const Guid id=trunk.guid;
    std::array<Guid,std::size(kPlaces)> seen{},filled{};
    for(uint32_t i=0;i<trunk.children;++i) {
        Item b{};
        if(!vh::invoke<bool>(kGetChild,inv,&id,i,&b) || !b.guid.valid() || !b.item || b.rest[0] ||
            std::memcmp(b.parent,id.w,16)!=0 || quantityOf(b)!=1) return false;
        const auto idx=placeIndex(b.slot);
        if(idx>=settings.stashSize || seen[idx].valid() ||
           std::find(seen.begin(),seen.end(),b.guid)!=seen.end()) return false;
        seen[idx]=b.guid;
        if(!b.children && knownBag(b.item)) continue;
        if(!knownBag(b.item)) {
            Item sample{};
            if(!b.children || !findChild(inv,b,kLootSlot,sample)) return false;
        }
        filled[idx]=b.guid;
    }
    // Preserve the usual sides of the first two slots. Higher slots fill
    // vacant mounts in slot order, even after removing a lower bag.
    out={filled[0],filled[1]};
    for(size_t i=2;i<settings.stashSize;++i) if(filled[i].valid()) {
        if(!out[0].valid()) out[0]=filled[i];
        else if(!out[1].valid()) out[1]=filled[i];
        else break;
    }
    return true;
}
void attach(Pair& r,int idx) {
    auto& side=r.sides[idx];
    vh::invoke<void>(0xF6BAC47309907DF6,side.prop,FALSE,FALSE,FALSE);
    vh::invoke<void>(kLook,side.prop,kEffect,kFill,r.pose.cloth.flatten);
    vh::invoke<void>(kAttach,side.prop,r.bike,0,r.pose.position(idx),r.pose.rotation(idx),FALSE,FALSE,FALSE,FALSE,2);
    side.retry=GetTickCount64()+350;
}
bool reposition(Pair& r,bool two,uint64_t now) {
    const auto& p=fit::profile(r.model);
    const auto geometry=fit::measure(r.bike,r.model,kBagModel);
    auto pose=fit::solve(r.bike,p,geometry,two);
    const bool adjust=!r.measured || two!=r.two || std::abs(r.pose.x-pose.x)>.018f ||
        std::abs(r.pose.y-pose.y)>.018f || std::abs(r.pose.z-pose.z)>.018f;
    if(adjust) {
        r.pose=pose;
        char line[220];
        std::snprintf(line,sizeof line,"%s, passenger=%d, seat %.3f/%.3f, luggage +/-%.3f %.3f %.3f m, rise %.1f, lean %.1f deg, flatten %.2f, bag %.3f x %.3f m",
            p.name,int(two),geometry.seat.y,geometry.seat.z,pose.x,pose.y,pose.z,
            pose.cloth.riseDeg,pose.cloth.leanDeg,pose.cloth.flatten,2*geometry.halfLength,2*geometry.halfDepth);
        say(line);
    }
    r.lastFit=now;
    r.measured=true;
    r.two=two;
    return adjust;
}
bool valid(Vehicle bike,uint64_t key) {
    return ENTITY::DOES_ENTITY_EXIST(bike) && modelOf(bike)==key && !vh::invoke<bool>(kIsDead,bike);
}
// Prefer the native slots for new bikes. If the inventory compacts after
// a withdrawal, keep the bag we can still identify on its original side.
Slots arrange(const Pair& r,Slots current) {
    for(int i=0;i<2;++i) {
        const auto& id=r.sides[i].id;
        if(id.valid() && current[1-i]==id) {
            std::swap(current[0],current[1]);
            break;
        }
    }
    return current;
}
// spawnObject may yield. Always re-read the exact bike and slot before
// attaching, even if the request returned a valid handle.
bool spawn(Pair& r,int i,Guid bag) {
    auto& side=r.sides[i];
    const auto& p=fit::profile(r.model);
    auto init=r.measured ? r.pose:fit::base(p,{},r.two);
    Vector3 at=ENTITY::world(r.bike,init.position(i));
    if(!(std::abs(at.x)<50000 && std::abs(at.y)<50000 && std::abs(at.z)<3500)) return false;
    Object obj{};
    const auto owner=PLAYER::PLAYER_PED_ID();
    const auto ok=vh::spawn(kBagModel,at,&obj);
    side.retry=GetTickCount64()+1800;
    if(!ok || !ours(obj)) {
        if(obj.valid()) remove(obj,r.bike);
        if(!side.attempts++) say("Bag object not ready. Will retry.");
        return true;
    }
    Slots fresh{};
    if(owner!=PLAYER::PLAYER_PED_ID() || !playing(owner) || !valid(r.bike,r.model) ||
        !slots(r.bike,fresh) || !(arrange(r,fresh)[i]==bag)) {
        remove(obj,r.bike);
        return true;
    }
    side={obj,bag};
    changed=true;
    recordObjects();
    const bool two=VEHICLE::GET_PED_IN_VEHICLE_SEAT(r.bike,0).valid();
    if(!r.measured || r.two!=two) {
        reposition(r,two,GetTickCount64());
        if(r.sides[1-i].prop.valid() && ours(r.sides[1-i].prop)) attach(r,1-i);
    }
    attach(r,i);
    return true;
}
bool update(Pair& r,const Slots& wanted,uint64_t now) {
    const bool two=VEHICLE::GET_PED_IN_VEHICLE_SEAT(r.bike,0).valid();
    const bool moved=r.measured && (two!=r.two || (now-r.lastFit>=6500 && ENTITY::GET_ENTITY_SPEED(r.bike)<.10f)) &&
        reposition(r,two,now);
    r.two=two;
    for(int i=0;i<2;++i) {
        auto& s=r.sides[i];
        if(s.prop.valid() && (!(s.id==wanted[i]) || !ours(s.prop))) {
            remove(s.prop,r.bike);
            s={};
            changed=true;
        }
        if(!wanted[i].valid()) { s={}; continue; }
        if(!s.prop.valid()) continue;
        if(moved) { s.attempts=0; attach(r,i); }
        else vh::invoke<void>(kLook,s.prop,kEffect,kFill,r.pose.cloth.flatten);
        if(!moved && now>=s.retry) {
            if(vh::invoke<bool>(kAttached,s.prop,r.bike)) {
                if(!s.attempts) say(i ? "Right bag attached.":"Left bag attached.");
                s.attempts=1;
                s.retry=now+650;
            } else if(++s.attempts<=4) attach(r,i);
            else {
                remove(s.prop,r.bike);
                s={};
                s.retry=now+2400;
                changed=true;
                say("Lost bag attachment. Retrying.");
            }
        }
    }
    for(int i=0;i<2;++i) if(wanted[i].valid() && !r.sides[i].prop.valid() && now>=r.sides[i].retry)
        return spawn(r,i,wanted[i]);
    return false;
}
bool tick(Vector3 me) {
    const auto now=GetTickCount64();
    for(auto& r:records) if(r.bike.valid() && (!valid(r.bike,r.model) || farFrom(me,r.bike)>range+8 ||
        now-r.lastGood>2500)) clear(r);
    for(int i=0;i<g_bikeCount;++i) {
        const auto v=g_bikes[i];
        if(!ENTITY::DOES_ENTITY_EXIST(v) || farFrom(me,v)>range || vh::invoke<bool>(kIsDead,v)) continue;
        const auto model=modelOf(v);
        if(!isMotorbike(model)) continue;
        Slots desired{};
        if(!slots(v,desired)) continue;
        Pair* r=nullptr;
        for(auto& slot:records) if(slot.bike==v) { r=&slot; break; }
        if(!desired[0].valid() && !desired[1].valid()) {
            if(r) clear(*r);
            continue;
        }
        if(!r) for(auto& slot:records) if(!slot.bike.valid()) { r=&slot; r->bike=v; r->model=model; break; }
        if(!r) continue;
        r->lastGood=now;
        if(settings.showBags && update(*r,arrange(*r,desired),now)) { recordObjects(); return true; }
    }
    recordObjects();
    return false;
}
} // namespace racks
