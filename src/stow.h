#pragma once
// The native stow list handles all retrieval and subsequent slots. On an
// empty motorcycle the stock animation can end without moving the item.
// Only finish that first move, once, and verify both sides afterwards.
struct Held {
    Ped ped;
    Entity bag;
    int inventory;
    Guid id;
    uint32_t type;
    std::map<uint32_t,int64_t> contents;
    bool operator==(const Held&) const=default;
};
bool contentsOf(int inv,const Item& b,std::map<uint32_t,int64_t>& out) {
    if(!b.guid.valid() || b.children>64 || quantityOf(b)!=1 || b.rest[0]) return false;
    alignas(16) const auto parent=b.guid;
    out.clear();
    std::set<std::string> seenItems;
    for(uint32_t i=0;i<b.children;++i) {
        Item x{};
        if(!vh::invoke<bool>(kGetChild,inv,&parent,i,&x) || !x.guid.valid() || !x.item || x.rest[0] ||
           x.children || x.slot!=kLootSlot || std::memcmp(x.parent,parent.w,16)!=0 ||
           quantityOf(x)<=0 || quantityOf(x)>1000000 || !seenItems.insert(textOf(x.guid)).second) return false;
        out[x.item]+=quantityOf(x);
    }
    return !out.empty() || knownBag(b.item);
}
bool carried(Ped ped,Held& out) {
    const auto bag=vh::invoke<Entity>(kFirstCarried,ped);
    if(!ENTITY::DOES_ENTITY_EXIST(bag)) return false;
    alignas(16) int32_t from[4]{};
    alignas(16) Guid id{};
    vh::invoke<void>(kItemOnEntity,bag,from,&id);
    Item b{};
    if(!id.valid() || !readItem(from[0],id,b)) return false;
    // A newly picked-up bag can still belong to its own world inventory.
    // Require a known stash bag or a character bag slot for that case.
    if(!knownBag(b.item) &&
       (from[0]!=vh::invoke<int>(kInventoryFromPed,ped) || (b.slot!=0x2A0DE6F6 && b.slot!=0x42ED18B0))) return false;
    out={ped,bag,from[0],id,b.item,{}};
    return contentsOf(from[0],b,out.contents);
}
bool stillHere(Ped ped,Vehicle v) {
    if(PLAYER::PLAYER_PED_ID()!=ped || !playing(ped) || !walking(ped) ||
       !g_given.info || g_given.bike!=v || !ENTITY::DOES_ENTITY_EXIST(v) || modelOf(v)!=g_given.key ||
       vh::invoke<bool>(kIsDead,v) || !(ENTITY::GET_ENTITY_SPEED(v)<.6f) ||
       VEHICLE::GET_PED_IN_VEHICLE_SEAT(v,-1).valid()) return false;
    const auto at=placeAt(v,ENTITY::GET_ENTITY_COORDS(ped,TRUE));
    return at.back>=kKeepFrom && at.back<=kKeepTo && std::abs(at.side)<=kKeepSide;
}
bool confirm(const Held& held,Vehicle bike,int inv,Guid trunk) {
    int now{};
    Item target{},item{},prior{};
    std::map<uint32_t,int64_t> goods;
    if(!ENTITY::DOES_ENTITY_EXIST(bike) || !storeOf(bike,now,target) || inv!=now || !(trunk==target.guid) ||
       !target.children || target.children>settings.stashSize || !findChild(inv,target,kFirstPlace,item) || item.item!=held.type ||
       !contentsOf(inv,item,goods) || goods!=held.contents || readItem(held.inventory,held.id,prior)) return false;
    if(ENTITY::DOES_ENTITY_EXIST(held.bag)) {
        alignas(16) Guid link{};
        alignas(16) int where[4]{};
        vh::invoke<void>(kItemOnEntity,held.bag,where,&link);
        // Never dispose a reference which has been reused by a different item.
        if(link.valid() && !(link==held.id) && !(link==item.guid)) return false;
        ENTITY::SET_ENTITY_AS_MISSION_ENTITY(held.bag,TRUE,TRUE);
        alignas(16) Entity handle[2]{held.bag,{}};
        vh::invoke<void>(kDeleteCarriable,handle);
    }
    say("First stash bag verified. Item types and counts match.");
    return true;
}
void stow() {
    const auto v=g_given.bike;
    const auto ped=PLAYER::PLAYER_PED_ID();
    Held initial{};
    if(!stillHere(ped,v) || !carried(ped,initial)) return;
    itemsAway(); // suspend the loadout override before any transfer wait
    int to{};
    Item trunk{};
    for(int i=0;!storeOf(v,to,trunk);++i) {
        if(i>=30) return say("No storage, no transfer.");
        WAIT(50);
        if(!stillHere(ped,v)) return;
    }
    if(trunk.children || to==initial.inventory) return;
    alignas(16) const Guid target=trunk.guid;
    alignas(16) uint8_t task[256]{};
    const uint32_t action=3,mode=2;
    std::memcpy(task+4,&action,4);
    std::memcpy(task+0x10,&v,sizeof v);
    std::memcpy(task+0x34,&mode,4);
    // Let the game handle audio. The extra sound playback used to fault
    // in the first frame after the storage task on build 1794606036.
    say("First stash bag: starting storage task.");
    vh::invoke<bool>(kStorageTask,ped,task);
    for(DWORD start=GetTickCount();GetTickCount()-start<kBagMovesMs;) {
        WAIT(0);
        if(!stillHere(ped,v)) return say("Stow cancelled: storage no longer available.");
    }
    int inv{};
    Held current{};
    if(!storeOf(v,inv,trunk) || to!=inv || !(trunk.guid==target) || trunk.children!=0 ||
       !carried(ped,current) || !(initial==current)) return say("Stow changed during animation. No manual transfer.");
    alignas(16) const Guid source=current.id;
    alignas(16) Guid result[2]{};
    say("First stash bag: sending one inventory transfer.");
    vh::invoke<bool>(kTransfer,current.inventory,to,&source,int64_t{1},&target,kFirstPlace,result);
    for(DWORD t=0;t<kAnswerMs;t+=50) {
        WAIT(50);
        if(PLAYER::PLAYER_PED_ID()!=ped || !playing(ped) || modelOf(v)!=g_given.key) return;
        if(confirm(current,v,to,target)) return;
    }
    say("First transfer not confirmed. No retry or removal.");
}
