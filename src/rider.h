#pragma once
// Included in badges. The game can reapply J/L on the very next HUD
// update. Filtering the final modifier append also covers deferred blips.
namespace rider {
constexpr Addr kAppendRva=0x2A56E30;
constexpr uint8_t kAppendStart[]={0x41,0x57,0x41,0x56,0x56,0x57,0x55,0x53,0x48,0x83,0xEC,0x38,0x8B,0x69,0x44,0x89,0xD6,0x48,0x8B,0x51,0x48,0x4C,0x89,0xC3};
using Append=void(*)(Addr,U32,Addr);
Append original{};
bool active{};

// Only the script thread publishes and retires markers. The HUD can
// remember a new initial without holding a lock or calling any natives.
// snapshot() limits the pool to 8192 entries, with a byte for generation.
struct Watch {
    U32 token{};
    uint16_t index{};
    uint8_t generation{},letter{};
    Marker marker() const { return {U32(index)<<8 | generation,token}; }
    U32 requested() const { return letter==1 ? kJason : letter==2 ? kLucia : 0; }
};
static_assert(sizeof(Watch)==8 && std::atomic<Watch>::is_always_lock_free);
std::atomic<Watch> watched[limit]{};
void reset() {
    for(auto& slot:watched) slot.store({});
}
void forgetMissing(const Pins& pins) {
    for(auto& slot:watched) {
        const auto key=slot.load().marker();
        if(key.id && std::none_of(pins.data,pins.data+pins.count,[&](const Pin& p){return p.mark==key;}))
            slot.store({});
    }
}
U32 watch(Marker key,bool enable) {
    std::atomic<Watch>* empty=nullptr;
    for(auto& slot:watched) {
        const auto current=slot.load();
        if(current.marker()==key) return (enable ? current : slot.exchange({})).requested();
        if(!current.marker().id && !empty) empty=&slot;
    }
    if(enable && empty && key.id && key.id>>8<8192)
        empty->store({key.token,uint16_t(key.id>>8),uint8_t(key.id),0});
    return 0;
}
bool suppress(Addr pin,U32 mod) {
    if(!initial(mod) || !pin || get<U32>(pin+0x100)!=kBike || get<uint8_t>(pin+0x14A) ||
       !personalStyle(get<U32>(pin+0x88))) return false;
    const Marker key{get<U32>(pin+0x140),get<U32>(pin+0xC8)};
    if(!key.id) return false;
    for(auto& slot:watched) {
        auto current=slot.load();
        if(current.marker()!=key) continue;
        const auto size=get<U32>(pin+0x44);
        const auto* const list=get<const U32*>(pin+0x48);
        if(!size || size>64 || !list || std::find(list,list+size,kModifier)==list+size) return false;
        if(current.requested()==mod) return true;
        auto updated=current;
        updated.letter=mod==kJason ? 1 : 2;
        return slot.compare_exchange_strong(current,updated);
    }
    return false;
}
void append(Addr pin,U32 mod,Addr definition) {
    if(!suppress(pin,mod)) original(pin,mod,definition);
}
void install() {
    if(!mapReady) return;
    auto* entry=reinterpret_cast<void*>(g_base+kAppendRva);
    void* previous{};
    if(matches(g_base+kAppendRva,kAppendStart,sizeof kAppendStart) &&
       MH_CreateHook(entry,reinterpret_cast<void*>(&append),&previous)==MH_OK) {
        std::memcpy(&original,&previous,sizeof previous);
        if(MH_EnableHook(entry)==MH_OK) {
            active=true;
            return say("Motorcycle markers: rider initial filter active.");
        }
    }
    say("Motorcycle marker filter unavailable. Leaving original map icons active.");
}
} // namespace rider
