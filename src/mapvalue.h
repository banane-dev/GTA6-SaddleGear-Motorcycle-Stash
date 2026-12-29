#pragma once
// Included in badges. The pause menu reads two different things for a
// personal vehicle: a cached {stash, animal} pair by registration and
// an indicator by map point. Neither is the price of the vehicle.
namespace card {
constexpr U32 points[]={0x0D37D8C8,0xD283E361};
constexpr U32 owners[]={0x072B3FF4,0xD058819F};
constexpr Addr kPricesRva=0x1907320,kDatabase=0xABB9AA8;
constexpr uint8_t kPricesStart[]={0x56,0x57,0x53,0x85,0xD2,0x0F,0x88,0xCE,0x00,0x00,0x00,0x48,0x8B,0x05,0x76,0x27,0x2B,0x09};
constexpr Addr kPointRva=0x3CD4AC0;
constexpr uint8_t kPointStart[]={0x56,0x57,0x48,0x83,0xEC,0x28,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x34,0x48,0x8D,0x3D,0x0A,0xFA,0xDF,0x06};
bool active{};
void (*original)(NativeCall*){};
std::atomic<U32> visible[2]{};
std::atomic<bool> requested{};

// Match the pause card's complete status check (63842). No other
// script, blip, quest or phone lookup gets a new global stash flag.
struct Query {
    U32 point{},step{};
    bool next(U32 id,U32 flag,bool yes) {
        constexpr U32 order[]={7,8,9,7,8,10};
        if(yes || point!=id || flag!=order[step]) {
            point=id;
            step=(!yes && flag==7) ? 1u : 0u;
            return false;
        }
        if(++step!=std::size(order)) return false;
        step=0;
        return true;
    }
};
void status(NativeCall* call) {
    // The result slot may alias the input.
    const auto* args=call->count>=0 ? call->args : nullptr;
    const auto id=args ? U32(args[0]):0, flag=args ? U32(args[1]):0;
    original(call);
    static thread_local Query query{};
    if(!call->answer || (id!=points[0] && id!=points[1])) { query={}; return; }
    if(query.next(id,flag,*call->answer!=0) && visible[id==points[1]].load() &&
       !askedByMod(_ReturnAddress())) {
        *call->answer=1;
        requested.store(true);
    }
}
void install() {
    void* previous{};
    auto* entry=reinterpret_cast<void*>(g_base+kPointRva);
    if(mapReady && matches(g_base+kPricesRva,kPricesStart,sizeof kPricesStart) &&
       matches(g_base+kPointRva,kPointStart,sizeof kPointStart) &&
       MH_CreateHook(entry,reinterpret_cast<void*>(&status),&previous)==MH_OK) {
        std::memcpy(&original,&previous,sizeof previous);
        if(MH_EnableHook(entry)==MH_OK) {
            active=true;
            return say("Map: motorcycle stash value integration active.");
        }
    }
    say("Map: stash values unavailable. Other indicators remain independent.");
}

// Cash proceeds, not the acquisition table at +30. Each offer may
// contain several currencies. Sum the cash components within one offer,
// never all the offers. Do not retain native database pointers.
int bestCash(Addr db,U32 item) {
    if(db<65536 || !item) return -1;
    const auto rows=get<Addr>(db+0x60);
    const auto count=get<uint16_t>(db+0x68);
    if(rows<65536 || !count) return -1;
    U32 lo=0,hi=count;
    while(lo<hi) {
        const auto mid=lo+(hi-lo)/2;
        if(get<U32>(rows+40*mid)<item) lo=mid+1; else hi=mid;
    }
    const auto row=rows+40*lo;
    if(lo==count || get<U32>(row)!=item) return 0;
    if(get<U32>(row+16)!=item) return -1;
    const auto offers=get<Addr>(row+24);
    const auto n=get<uint16_t>(row+32);
    if(n>128 || (n && offers<65536)) return -1;
    int best=0;
    for(U32 i=0;i<n;++i) {
        const auto offer=offers+48*i;
        const auto prices=get<Addr>(offer+16);
        const auto size=get<uint16_t>(offer+24);
        if(size>32 || (size && prices<65536)) return -1;
        int cash=0;
        for(U32 j=0;j<size;++j) {
            if(get<U32>(prices+8*j)!=0x7C407083) continue;
            const auto part=get<int>(prices+8*j+4);
            if(part<0 || part>INT_MAX-cash) return -1;
            cash+=part;
        }
        best=(std::max)(best,cash);
    }
    if(get<Addr>(db+0x60)!=rows || get<uint16_t>(db+0x68)!=count ||
       get<Addr>(row+24)!=offers || get<uint16_t>(row+32)!=n || get<U32>(row)!=item) return -1;
    return best;
}
int value(Addr db,const std::vector<BagNote>& bags) {
    int total=0;
    for(const auto& bag:bags) for(const auto& stack:bag.loot) {
        const auto unit=bestCash(db,stack.item);
        if(unit<0 || stack.quantity<1 || stack.quantity>1000000 ||
           (unit && stack.quantity>(INT_MAX-total)/unit)) return -1;
        total+=int(stack.quantity)*unit;
    }
    return total;
}

// These three small script dictionaries belong to the same personal
// vehicle manager. Verify their headers, chains and value types first.
// Only the two-integer UI cache can ever be edited. Do not allocate,
// resize, move any references, or repurpose another vehicle's entry.
constexpr U32 none=UINT32_MAX;
struct Table {
    Addr dict{},heads{},data{};
    U32 capacity{},used{},stride{};
    Addr entry(U32 index) const { return data+index*stride; }
    Addr bucket(U32 hash) const { return heads+4*(hash%capacity); }
    static bool array(Heap h,Addr p,U32 n,U32 size) {
        return h.object(p,40+n*size) && (get<Addr>(p)&0x00FFFFFFFFFFFFFFull)==g_base+0xABC4750 &&
            get<U32>(p+8)==n && get<U32>(p+12)==n && get<U32>(p+16)==size;
    }
    bool open(Heap h,Addr p,U32 size) {
        if(!h.object(p,48) || get<U32>(p+40)!=(size==24 ? 0x40801u:0x40803u) ||
           get<U32>(p+44)!=(size==24 ? 0x80010u : size==16 ? 0x4000Cu : 0x8000Cu)) return false;
        const auto a=get<Addr>(p+8),b=get<Addr>(p+16);
        if(!h.object(a,40) || !h.object(b,40)) return false;
        const auto n=get<U32>(a+8),count=get<U32>(p+24),free=get<U32>(p+36);
        if(!n || n>512 || count>n || free>count || !array(h,a,n,4) || !array(h,b,n,size)) return false;
        *this={p,a+40,b+40,n,count,size};
        bool seen[512]{};
        U32 total=0;
        for(U32 i=0;i<=n;++i) {
            U32 index=get<U32>(i==n ? dict+32:heads+4*i);
            U32 length=0;
            while(index!=none) {
                if(index>=used || seen[index]) return false;
                seen[index]=true;
                ++length;
                ++total;
                const auto row=entry(index);
                auto hash=get<U32>(row);
                if(i==n ? hash!=none : (hash!=(get<U32>(row+8)&0x7FFFFFFFu) || hash%n!=i)) return false;
                index=get<U32>(row+4);
            }
            if(i==n && length!=free) return false;
        }
        return total==used;
    }
    Addr find(U32 key) const {
        for(U32 i=0;i<used;++i) {
            const auto row=entry(i);
            if(get<U32>(row)!=none && get<U32>(row+8)==key) return row;
        }
        return 0;
    }
};
template<class T> void put(Addr p,T value) {
    std::memcpy(reinterpret_cast<void*>(p),&value,sizeof value);
}
struct Cache : Table {
    void bump() const { put(dict+28,get<U32>(dict+28)+1); }
    Addr insert(U32 key,int amount) {
        const auto free=get<U32>(dict+36);
        const auto index=free ? get<U32>(dict+32) : used;
        if(index>=capacity || find(key)) return 0;
        const auto link=bucket(key&0x7FFFFFFFu),row=entry(index);
        if(free) {
            put(dict+32,get<U32>(row+4));
            put(dict+36,free-1);
        } else put(dict+24,++used);
        put(row,key&0x7FFFFFFFu);
        put(row+4,get<U32>(link));
        put(row+8,key);
        put(row+12,amount);
        put(row+16,0u);
        put(link,index);
        bump();
        return row;
    }
    void erase(Addr row) {
        auto link=bucket(get<U32>(row));
        for(U32 i=0;i<used;++i) {
            const auto index=get<U32>(link);
            if(index>=used) return;
            if(entry(index)==row) {
                put(link,get<U32>(row+4));
                std::memset(reinterpret_cast<void*>(row),0,20);
                if(index+1==used) put(dict+24,--used);
                else {
                    put(row,none);
                    put(row+4,get<U32>(dict+32));
                    put(dict+32,index);
                    put(dict+36,get<U32>(dict+36)+1);
                }
                bump();
                return;
            }
            link=entry(index)+4;
        }
    }
};

struct Manager {
    Table registrations,markers;
    Cache values;
    bool open(Heap h,Addr p) {
        if(!h.object(p,0x130) || get<uint8_t>(p+8)>1) return false;
        const auto who=get<U32>(p+0x124);
        return (who==owners[0] || who==owners[1]) &&
            registrations.open(h,get<Addr>(p+0x18),24) &&
            markers.open(h,get<Addr>(p+0xE8),16) &&
            values.open(h,get<Addr>(p+0xF0),20);
    }
    const Bike* match(Heap h,U32 point) const {
        const auto marker=markers.find(point);
        if(!marker) return nullptr;
        const auto id=get<U32>(marker+12);
        const auto item=registrations.find(id);
        if(!item) return nullptr;
        const auto vehicle=get<Addr>(item+16);
        if(!h.object(vehicle,0x148)) return nullptr;
        const auto record=vehicle+0xB8;
        for(const auto& b:bikes)
            if(b.wanted && b.amount>0 && b.record==record && b.key.id==id && b.key.valid() &&
               get<Guid>(record)==b.item && get<U32>(record+0x7C)==id &&
               get<U64>(record+0x88)==b.key.model && fit::profile(b.key.model).key) return &b;
        return nullptr;
    }
};
struct Added {
    U32 id{};
    int amount{};
    bool inserted{};
    bool operator==(const Added&) const=default;
};
Added mine[2]{};
Addr manager{},cache{};
Addr scan{};
U64 retry{};
Heap heap{};
bool busy() { return mine[0].id || mine[1].id; }
bool pending() { return busy() || visible[0].load() || visible[1].load(); }
void hide() { for(auto& id:visible) id.store(0); }
void reset() {
    hide();
    for(auto& x:mine) x={};
    manager=cache=scan=retry=0;
    heap={};
}
// The loader can detach the ASI without one last script frame. Keep
// ownership across that reload, never a pointer to a dictionary row.
constexpr char retained[]="SADDLEGEAR_MAP_VALUES";
void save() {
    char text[144]{};
    std::snprintf(text,sizeof text,"%llX %llX %llX %llX %X %d %u %X %d %u",
        heap.start,heap.bytes,manager,cache,mine[0].id,mine[0].amount,unsigned(mine[0].inserted),
        mine[1].id,mine[1].amount,unsigned(mine[1].inserted));
    SetEnvironmentVariableA(retained,busy() ? text:nullptr);
}
void resume() {
    char text[144]{};
    auto n=GetEnvironmentVariableA(retained,text,sizeof text);
    if(!n || n>=sizeof text) return;
    unsigned a{},b{};
    if(sscanf_s(text,"%llx %llx %llx %llx %x %d %u %x %d %u",
        &heap.start,&heap.bytes,&manager,&cache,&mine[0].id,&mine[0].amount,&a,
        &mine[1].id,&mine[1].amount,&b)!=10 || !heap.good() ||
        !heap.object(manager,0x130) || !heap.object(cache,48) || a>1 || b>1) {
        reset();
        return;
    }
    mine[0].inserted=a!=0;
    mine[1].inserted=b!=0;
}
void sync(Heap h,Manager& m,bool any) {
    auto& t=m.values;
    if(cache!=t.dict) { for(auto& x:mine) x={}; cache=t.dict; }
    const Bike* desired[2]{};
    if(any) for(size_t i=0;i<2;++i) desired[i]=m.match(h,points[i]);
    // Release first, including on owner swaps. Leave new game-supplied
    // prices and animal values intact. Never change a non-bike's amount.
    for(size_t i=0;i<2;++i) {
        auto& x=mine[i];
        if(!x.id) continue;
        auto row=t.find(x.id);
        const auto reg=m.registrations.find(x.id);
        if(!row || !reg || !h.object(get<Addr>(reg+16),0x148) ||
           !fit::profile(get<U64>(get<Addr>(reg+16)+0x140)).key ||
           get<int>(row+12)!=x.amount || get<int>(row+16)!=0) { x={}; continue; }
        if(desired[i] && desired[i]->key.id==x.id) {
            if(x.amount!=desired[i]->amount) {
                x.amount=desired[i]->amount;
                put(row+12,x.amount);
                t.bump();
            }
            continue;
        }
        visible[i].store(0);
        if(x.inserted) t.erase(row);
        else { put(row+12,0); t.bump(); }
        x={};
    }
    for(size_t i=0;i<2;++i) {
        auto b=desired[i];
        U32 ready=0;
        if(b) {
            const auto key=b->key.id;
            auto row=t.find(key);
            if(!row) {
                row=t.insert(key,b->amount);
                if(row) mine[i]={key,b->amount,true};
            } else if(!get<U64>(row+12)) {
                put(row+12,b->amount);
                t.bump();
                mine[i]={key,b->amount,false};
            }
            if(row && get<int>(row+12)==b->amount && !get<int>(row+16)) ready=key;
        }
        visible[i].store(ready);
    }
}
void update(Heap h,bool any,U64 now) {
    if(heap!=h) { reset(); heap=h; }
    Manager m{};
    if(!m.open(h,manager)) {
        hide();
        if(!any || now<retry) return;
        // A heap move invalidates all object hints. Bound the search per tick.
        const auto end=(std::min)(h.bytes-0x130,scan+(2u<<20));
        for(;scan<end;scan+=8) {
            const auto p=h.start+scan;
            const auto who=get<U32>(p+0x124);
            if((who==owners[0] || who==owners[1]) && m.open(h,p) &&
                (m.match(h,points[0]) || m.match(h,points[1]))) { manager=p; scan=0; break; }
        }
        if(scan>=end) {
            if(scan>=h.bytes-0x130) { scan=0; retry=now+1200; }
            return;
        }
    }
    sync(h,m,any);
}
void refresh(Heap h,bool any,U64 now) {
    if(!active || !lockGame || !unlockGame) return;
    static bool logged=false;
    if(requested.exchange(false) && !logged) {
        say("Map: pause card requested the motorcycle stash row.");
        logged=true;
    }
    const auto first=mine[0],second=mine[1];
    auto* lock=reinterpret_cast<void*>(g_base+kLockObjectRva);
    __try {
        lockGame(lock);
        __try {
            if(h.good() && story()==h) update(h,any,now);
            else hide();
        } __finally { unlockGame(lock); }
    } __except(EXCEPTION_EXECUTE_HANDLER) {
        hide();
        active=false;
        say("Map: value refresh suspended. Storage and badges remain active.");
    }
    if(first!=mine[0] || second!=mine[1]) {
        logged=false;
        save();
        char line[128];
        std::snprintf(line,sizeof line,"Map: motorcycle stash values updated (%d, %d).",mine[0].amount,mine[1].amount);
        say(line);
    }
}
int price(const std::vector<BagNote>& bags) {
    if(!active || bags.empty()) return 0;
    __try { return value(get<Addr>(g_base+kDatabase),bags); }
    __except(EXCEPTION_EXECUTE_HANDLER) { return -1; }
}
} // namespace card
