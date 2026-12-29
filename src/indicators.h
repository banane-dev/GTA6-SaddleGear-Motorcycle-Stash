// Read-only registration lookup. The UI gets the same bag glyph as a car.
// No second blip, inventory mirror, changes to ownership or writes to saves.
#pragma once
namespace badges {
using Addr=uintptr_t;
using U32=uint32_t;
using U64=uint64_t;
constexpr U32 kBag=fit::boneId("blip_overlay_bag"), kColor=0x5C0394D0,
    kBike=fit::boneId("blip_motorcycle"), kStyle=fit::boneId("blip_style_personal_vehicle"),
    kModifier=fit::boneId("blip_modifier_personal_stash_bag");
static_assert(kBag==0xD229D2E9 && kBike==0xAC87DCA2 && kModifier==0x1F3EF202 && kStyle==0xD5287ECC);
// The personal vehicle script (shared 61F6C2) puts the rider's initial
// in the very same corner as the stash glyph. A loaded car has only the
// stash modifier. Remember exactly which initial we temporarily displaced.
constexpr U32 kJason=0x3081450D,kLucia=0x90300B6B;
bool initial(U32 value) { return value==kJason || value==kLucia; }
bool personalStyle(U32 style) {
    return style==kStyle || style==0xA19A6223 || style==0x243F1DF5 || style==0x456F5453;
}
constexpr Addr kPoolRva=0xC1A91C,kNotifyRva=0x1517F10,kBlips=0x7BC6828;
constexpr uint8_t kPoolStart[]={0x48,0x8B,0x0D,0x05,0xBF,0xFA,0x06,0x89,0xF8,0xC1,0xE8,0x08,0x3B,0x41,0x0C,0x73,0x4E};
constexpr uint8_t kNotifyStart[]={0x56,0x57,0x53,0x48,0x83,0xEC,0x30,0x48,0x89,0xCE,0xE8,0x21};
using Notify=void(*)(Addr);
Notify notify{};
bool mapReady{},fault{};
template<class T> T get(Addr p) {
    T value{};
    std::memcpy(&value,reinterpret_cast<const void*>(p),sizeof(T));
    return value;
}
struct Heap {
    Addr start{},bytes{};
    bool good() const {
        return start>=65536 && !(start&7) && bytes>=4096 && bytes<=(64u<<20) &&
            !(bytes&7) && start<0x800000000000ull-bytes;
    }
    bool has(Addr p,size_t size) const {
        return p>=start && size<=bytes && p-start<=bytes-size;
    }
    bool object(Addr p,size_t size) const { return !(p&7) && has(p,size); }
    bool operator==(const Heap&) const=default;
};
Heap story() { return {get<Addr>(g_base+0xABCE178),get<Addr>(g_base+0xABCE1B0)}; }
struct Key {
    U32 id{};
    U64 model{};
    bool valid() const { return id && id!=UINT32_MAX && model && model!=UINT64_MAX; }
    bool operator==(const Key&) const=default;
};
struct Bike {
    Guid item{};
    Key key{};
    Addr record{};
    Vector3 pos{};
    bool hasPos{},wanted{};
    int amount{};
};
constexpr size_t limit=32;
Bike bikes[limit]{};
bool located(Vector3 v) {
    return std::abs(v.x)<50000 && std::abs(v.y)<50000 && std::abs(v.z)<3500 &&
        (v.x!=0 || v.y!=0 || v.z!=0);
}
Bike* track(Guid id) {
    if(!id.valid()) return nullptr;
    Bike* slot=nullptr;
    for(auto& b:bikes) {
        if(b.item==id) { b.wanted=true; return &b; }
        if(!b.item.valid() && !slot) slot=&b;
    }
    if(slot) { slot->item=id; slot->wanted=true; }
    return slot;
}
bool carrying(Key key) {
    if(!key.valid()) return false;
    for(const auto& b:bikes) if(b.wanted && b.key==key) return true;
    return false;
}
#include "mapvalue.h"
bool collect(U64 now) {
    for(auto& b:bikes) { b.wanted=false; b.hasPos=false; b.amount=0; }
    if(g_decided && !journalFault) for(const auto& [text,bags]:g_notes) {
        if(bags.empty() || !validId(text)) continue;
        Guid id{};
        for(int i=0;i<4;++i) parseNumber(text.substr(i*8,8),id.w[i],16);
        if(auto* b=track(id)) b->amount=card::price(bags);
    }
    // A confirmed trunk reading works before a journal flush and even if
    // the bag object is still streaming. Never key a marker by model alone.
    for(const auto& r:racks::records) {
        if(!r.bike.valid() || now-r.lastGood>600 || !racks::valid(r.bike,r.model)) continue;
        alignas(16) Guid id{};
        alignas(16) int ledger[4]{};
        if(g_unlinked.on && g_unlinked.bike==r.bike) id=g_unlinked.item;
        else vh::invoke<void>(kItemOnEntity,r.bike,ledger,&id);
        if(!id.valid()) continue;
        auto* b=track(id);
        if(!b) continue;
        // A streamed compartment supersedes the journal, never add both.
        if(card::active && !packing::awaiting(r.bike)) {
            int inventory{};
            Item root{},trunk{};
            std::vector<BagNote> live;
            if((physicalStore(r.bike,inventory,root,trunk) || storeOf(r.bike,inventory,trunk)) &&
               bagsIn(inventory,trunk,live)) b->amount=card::price(live);
        }
        constexpr U32 owner=0x45EEBD7D;
        if(vh::invoke<bool>(0x3F960D8D8DCAAD87,owner,3) && vh::invoke<bool>(0xCB9B2320262E3240,r.bike,owner)) {
            const Key current{vh::invoke<U32>(0x889D0264BB249D8D,r.bike,owner),r.model};
            if(current.valid()) b->key=current;
        }
        b->pos=ENTITY::GET_ENTITY_COORDS(r.bike,TRUE);
        b->hasPos=located(b->pos);
    }
    bool any=false;
    for(auto& b:bikes) {
        if(!b.wanted) b={};
        else any=true;
    }
    return any;
}
// Personal-vehicle records are also available while the bike isn't streamed.
// Relative to the full inventory GUID the vehicle ID is at +7C, model at +88.
// Match the same ID/model used by Scooter Bros. A heap move invalidates hints.
bool registration(Heap h,Addr p,Bike& b) {
    if(!h.object(p,0x90) || !(get<Guid>(p)==b.item)) return false;
    const Key key{get<U32>(p+0x7C),get<U64>(p+0x88)};
    if(!key.valid() || (b.key.valid() && key!=b.key) || !fit::profile(key.model).key) return false;
    b.key=key;
    b.record=p;
    auto pos=get<Vector3>(p+0x30);
    if(located(pos)) { b.pos=pos; b.hasPos=true; }
    return true;
}
constexpr U32 appId=0xBB08193C,phoneId=0xC44A10D7,listPage=0xB05C3242;
bool app(Heap h,Addr p) {
    auto active=[&](Addr q,U32 id) {
        return h.object(q,20) && get<uint8_t>(q+8)==1 && get<U32>(q+12)==id;
    };
    if(!h.object(p,0x190) || !active(p,appId)) return false;
    auto screen=get<Addr>(p+0x188);
    return screen!=p && active(get<Addr>(p+0x180),phoneId) && active(screen,appId) &&
        get<U32>(screen+16)==listPage;
}
Heap lastHeap{};
Addr phone{},cursor{};
size_t changed{};
U64 nextScan{};
void discover(Heap h,bool phoneUp,U64 now) {
    if(lastHeap!=h) { lastHeap=h; cursor=phone=changed=nextScan=0; }
    bool missing=false;
    U32 firstWord=0;
    bool mixed=false;
    for(auto& b:bikes) if(b.wanted && !registration(h,b.record,b)) {
        if(missing && firstWord!=b.item.w[0]) mixed=true;
        firstWord=b.item.w[0];
        b.record=0; missing=true;
    }
    if(phone && !app(h,phone)) { phone=0; changed=0; cursor=nextScan=0; }
    // The device task can end while the app is still on screen.
    bool findPhone=settings.showBagIcons && !phone && (phoneUp || now>=nextScan);
    if(!findPhone && (!missing || now<nextScan)) return;
    const Addr stop=(std::min)(h.bytes,cursor+(phoneUp ? 4u<<20:2u<<20));
    for(;cursor<stop;cursor+=8) {
        auto q=h.start+cursor;
        if(findPhone && get<U32>(q+4)==appId && app(h,q-8)) { phone=q-8; findPhone=false; }
        if(!missing && !findPhone) { cursor=0; nextScan=now+1200; break; }
        if(!missing) continue;
        // A cheap first-word filter keeps resolution bounded in a large garage.
        auto word=get<U32>(q);
        if(!mixed && word!=firstWord) continue;
        for(auto& b:bikes) if(b.wanted && !b.record && word==b.item.w[0] && registration(h,q,b)) {
            missing=false;
            for(const auto& other:bikes) if(other.wanted && !other.record) missing=true;
            break;
        }
    }
    if(cursor>=h.bytes) { cursor=0; nextScan=now+1800; }
}

// GameModes 23B642 combines three lists with empty rows between sections.
// Validate the whole mapping before touching either field of a visible row.
struct Rows { Addr data{}; U32 count{}; };
bool list(Heap h,Addr p,U32 stride,Rows& result) {
    if(!h.object(p,24)) return false;
    auto a=get<Addr>(p+8);
    auto n=get<U32>(p+16);
    if(!n) { result={}; return true; }
    if(n>1024 || !h.object(a,40+size_t(stride)*n) ||
        (get<Addr>(a)&0x00FFFFFFFFFFFFFFull)!=g_base+0xABC4750 ||
        get<U32>(a+8)<n || get<U32>(a+16)!=stride) return false;
    result={a+40,n};
    return true;
}
struct Badge { U32 glyph{},color{}; bool operator==(const Badge&) const=default; };
constexpr Badge wanted{kBag,kColor};
// GameModes 1A341D uses different glyphs for phone rows than the
// personal-vehicle modifiers on the map. Keep the actual letter and tint
// from this vehicle's row, even when the other protagonist owns it.
constexpr U32 phoneJason=0xD1F6831A,phoneLucia=0x8F027D27;
bool phoneInitial(U32 glyph) { return glyph==phoneJason || glyph==phoneLucia; }
struct Row { Addr p{}; Key key{}; U32 index{}; bool operator==(const Row&) const=default; };
struct Change { Row row{}; Badge previous{}; };
Change changes[limit]{};
void paint(Addr p,Badge value) {
    std::memcpy(reinterpret_cast<void*>(p+0x20),&value,sizeof(value));
    notify(p+0x20);
    notify(p+0x24);
}
void phoneRows(Heap h) {
    if(!notify || !app(h,phone)) { changed=0; return; }
    Rows sections[3]{},view{};
    if(!list(h,get<Addr>(phone+0xA8),64,sections[0]) ||
       !list(h,get<Addr>(phone+0xB8),64,sections[1]) ||
       !list(h,get<Addr>(phone+0xB0),64,sections[2]) ||
       !list(h,get<Addr>(phone+0xC0),8,view)) return;
    auto total=sections[0].count+sections[1].count+sections[2].count;
    if(view.count>total+2) return;
    Row rows[limit]{};
    size_t n=0;
    U32 section=0,offset=0;
    // The game skips -1 records in all three lists. Their slots still
    // contribute to the section count, but have no corresponding UI row.
    auto nextVehicle=[&]()->Addr {
        while(section<3) {
            if(offset==sections[section].count) { ++section; offset=0; continue; }
            auto v=sections[section].data+64*offset++;
            if(get<U32>(v)!=UINT32_MAX) return v;
        }
        return 0;
    };
    U32 separators=0;
    for(U32 i=0;i<view.count;++i) {
        auto p=get<Addr>(view.data+i*8);
        if(!h.object(p,0x38) || get<U32>(p+8)!=i) return;
        auto empty=get<uint8_t>(p+0x30);
        if(empty>1 || (empty && ++separators>2)) return;
        if(empty) continue;
        const auto v=nextVehicle();
        if(!v) return;
        Key key{get<U32>(v),get<U64>(v+24)};
        if(get<U32>(p+24)!=kBike || !key.valid() || !fit::profile(key.model).key || get<uint8_t>(v+20) ||
            get<uint8_t>(v+11) || get<uint8_t>(v+12) || get<uint8_t>(v+56)) continue;
        if(n==limit) return;
        rows[n++]={p,key,i};
    }
    if(nextVehicle()) return;
    Change next[limit]{};
    size_t count=0;
    for(size_t i=0;i<n;++i) {
        auto row=rows[i];
        auto now=get<Badge>(row.p+0x20);
        auto old=std::find_if(changes,changes+changed,[&](const Change& c){return c.row==row;});
        const bool mine=old!=changes+changed && now==wanted;
        if(!carrying(row.key)) {
            if(mine) paint(row.p,old->previous);
            continue;
        }
        if(mine) { next[count++]=*old; continue; }
        // Never take over a native bag, an alert or an unfamiliar icon.
        if(now.glyph && !phoneInitial(now.glyph)) continue;
        next[count++]={row,now};
        paint(row.p,wanted);
    }
    if(!changed && count) say("Scooter Bros: bag badge applied to registered motorcycle.");
    if(changed && !count) say("Scooter Bros: released bag badge.");
    std::copy_n(next,count,changes);
    changed=count;
}

// Use the UI's own lock for both resolving the current rows and notifying
// the two overlay fields. Never reuse a heap pointer after a list rebuild.
void updatePhone(Heap h) {
    if(!lockGame || !unlockGame) return;
    auto* lock=reinterpret_cast<void*>(g_base+kLockObjectRva);
    lockGame(lock);
    __try { if(story()==h) phoneRows(h); }
    __finally { unlockGame(lock); }
}

// Read only live personal motorcycle markers under the same lock the HUD uses.
// Handle generation, independent marker key and icon must still match. Match
// a bike only at its recorded 3D position, never by distance to the player.
struct Marker { U32 id{},token{}; bool operator==(const Marker&) const=default; };
struct Pin { Marker mark{}; Vector3 pos{}; bool bag{}; U32 letter{}; };
struct Pins { Pin data[limit]{}; size_t count{}; };
struct Lease {
    Marker mark{};
    U32 restore{};
    bool added{};
    bool operator==(const Lease&) const=default;
};
Lease owned[limit]{};
size_t ownCount{};
bool snapshot(Pins& pins) {
    auto pool=get<Addr>(g_base+kBlips);
    if(!pool) return false;
    auto data=get<Addr>(pool),slots=get<Addr>(pool+40);
    auto stride=get<U32>(pool+8),capacity=get<U32>(pool+12);
    if(!data || !slots || stride!=0x150 || !capacity || capacity>8192) return false;
    for(U32 i=0;i<capacity;++i) {
        auto generation=get<U32>(slots+4*i)>>24;
        if(generation>=128) continue;
        auto p=data+stride*i;
        const auto id=get<U32>(p+0x140);
        if(!id || id>>8!=i || (id&127)!=generation || get<uint8_t>(p+0x14A) ||
            get<U32>(p+0x100)!=kBike) continue;
        const auto style=get<U32>(p+0x88);
        if(!personalStyle(style)) continue;
        auto n=get<U32>(p+0x44);
        auto listPtr=get<Addr>(p+0x48);
        if(!n || n>64 || !listPtr || pins.count>=limit) return false;
        bool bag=false;
        U32 letter=0;
        for(U32 j=0;j<n;++j) {
            const auto mod=get<U32>(listPtr+4*j);
            if(mod==kModifier) bag=true;
            if(initial(mod)) letter=letter ? UINT32_MAX:mod;
        }
        pins.data[pins.count++]={{id,get<U32>(p+0xC8)},get<Vector3>(p+0xD0),bag,letter};
    }
    return true;
}
bool markers(Pins& pins) {
    auto* lock=reinterpret_cast<void*>(g_base+kLockObjectRva);
    lockGame(lock);
    __try { return snapshot(pins); }
    __finally { unlockGame(lock); }
}
bool close(Vector3 a,Vector3 b) {
    const auto x=a.x-b.x,y=a.y-b.y,z=a.z-b.z;
    return x*x+y*y+z*z<.36f;
}
bool needed(const Pin& pin,const Pins& pins) {
    for(const auto& b:bikes) if(b.wanted && b.hasPos && close(b.pos,pin.pos)) {
        for(size_t i=0;i<pins.count;++i) {
            auto& other=pins.data[i];
            if(other.mark!=pin.mark && close(b.pos,other.pos)) return false;
        }
        return true;
    }
    return false;
}
#include "rider.h"
constexpr char pinCache[]="SADDLEGEAR_PIN_LEASES";
void savePins() {
    char text[limit*29+4]="v2 ";
    size_t n=3;
    for(size_t i=0;i<ownCount;++i) {
        const auto& lease=owned[i];
        n+=std::snprintf(text+n,sizeof text-n,"%08X %08X %08X %u ",
            lease.mark.id,lease.mark.token,lease.restore,unsigned(lease.added));
    }
    SetEnvironmentVariableA(pinCache,ownCount ? text:nullptr);
}
void loadPins() {
    // On a hot update a legacy lease contains just a handle and token.
    char text[limit*29+4]{};
    const auto n=GetEnvironmentVariableA(pinCache,text,sizeof text);
    if(!n || n>=sizeof text) return;
    const bool modern=std::strncmp(text,"v2 ",3)==0;
    const size_t width=modern ? 29:18;
    for(size_t i=modern ? 3:0;i+width<=n && ownCount<limit;i+=width) {
        Lease lease{};
        U32 added=1;
        if(sscanf_s(text+i,"%8x %8x",&lease.mark.id,&lease.mark.token)!=2 || !lease.mark.id) break;
        if(modern && (sscanf_s(text+i+18,"%8x %1u",&lease.restore,&added)!=2 ||
            (lease.restore && !initial(lease.restore)) || added>1)) break;
        lease.added=added!=0;
        owned[ownCount++]=lease;
    }
}
void map() {
    if(!mapReady) return;
    Pins pins{};
    if(!markers(pins)) return;
    rider::forgetMissing(pins);
    Lease next[limit]{};
    size_t count=0;
    for(size_t i=0;i<pins.count;++i) {
        const auto& p=pins.data[i];
        const auto past=std::find_if(owned,owned+ownCount,[&](const Lease& x){return x.mark==p.mark;});
        Lease lease=past==owned+ownCount ? Lease{p.mark}:*past;
        auto add=[&](U32 mod){return vh::invoke<bool>(0x40E921D099D2C9B5,p.mark.id,mod);};
        auto remove=[&](U32 mod){return vh::invoke<bool>(0xC2873E904FA62842,p.mark.id,mod);};
        const bool show=settings.showBagIcons && rider::active && needed(p,pins);
        if(!p.bag) lease.added=false;
        // Install the bag first. If it fails, leave the original icon intact.
        // Never take ownership of a stash modifier that the game supplied.
        if(show && !p.bag && add(kModifier)) {
            lease.added=true;
            say("Minimap: added motorcycle bag badge.");
        }
        const bool displaying=show && (p.bag || lease.added);
        const auto requested=rider::watch(p.mark,displaying);
        if(requested) lease.restore=requested;
        if(displaying) {
            if(initial(p.letter)) {
                // Entity-backed blips may queue the removal and return false.
                // Remember the original letter even on that path.
                lease.restore=p.letter;
                remove(p.letter);
            }
        } else {
            if(lease.added && remove(kModifier)) {
                lease.added=false;
                say("Minimap: removed motorcycle bag badge.");
            }
            // A new game-supplied initial wins. A failed restore is retried
            // only while this very marker generation and token still exist.
            if(!lease.added && lease.restore && (p.letter || add(lease.restore))) lease.restore=0;
        }
        if(displaying || lease.added || lease.restore) next[count++]=lease;
    }
    if(count==ownCount && std::equal(next,next+count,owned)) return;
    std::copy_n(next,count,owned);
    ownCount=count;
    savePins();
}
void init() {
    if(settings.showBagIcons && matches(g_base+kNotifyRva,kNotifyStart,sizeof kNotifyStart))
        notify=reinterpret_cast<Notify>(g_base+kNotifyRva);
    mapReady=matches(g_base+kPoolRva,kPoolStart,sizeof kPoolStart);
    loadPins();
    if(settings.showStashValue) card::resume();
    if(settings.showBagIcons && (!notify || !mapReady)) say("Display signature unavailable. Affected indicator disabled.");
}
U64 due{};
void refresh(bool any,bool up,U64 now) {
    __try {
        const auto h=story();
        if(h.good()) {
            if(any) discover(h,up,now);
            if(settings.showBagIcons && (phone || changed)) updatePhone(h);
        } else { phone=cursor=changed=0; }
        card::refresh(h,any,now);
        if((settings.showBagIcons && any) || ownCount) map();
    } __except(EXCEPTION_EXECUTE_HANDLER) {
        rider::reset();
        card::hide();
        fault=true;
        say("Unexpected display state. Indicators suspended, storage stays available.");
    }
}
void tick(Ped ped,U64 now) {
    if(fault || now<due || (!settings.showBagIcons && !settings.showStashValue && !ownCount)) return;
    bool any=collect(now);
    due=now+(any ? 120:230);
    // A quick restow must search again immediately with the phone open.
    if(!any) cursor=nextScan=0;
    if(!any && !ownCount && !changed && !card::pending()) return;
    bool up=settings.showBagIcons && any && !phone && vh::invoke<bool>(0x7D0DA88AD501AD08,ped,0);
    refresh(any,up,now);
}
void clear() {
    for(auto& bike:bikes) bike={};
    if(!fault && (ownCount || changed || card::busy())) refresh(false,false,0);
    card::hide();
    if(!card::busy()) card::reset();
    rider::reset();
    phone=cursor=changed=nextScan=due=0;
    lastHeap={};
}
} // namespace badges
