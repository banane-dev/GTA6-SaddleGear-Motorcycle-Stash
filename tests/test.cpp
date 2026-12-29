// Unit and integration harness. All data, entities and native results are local.
#pragma warning(disable:4324) // the simulated inventory intentionally holds alignas(16) records in a map
#include "vice.hpp"
static uint64_t fakeTime=100000;
#define GetTickCount64() fakeTime
#define GetTickCount() static_cast<DWORD>(fakeTime)
// The loader suite exercises the real ASI entry point with a test provider.
#define SADDLEGEAR_UNIT_TEST
#include "../src/plugin.cpp"
#include <random>
#include <limits>
#include <stdexcept>
using U=uint64_t;
using I=uint32_t;
int checks{};
#define CHECK(x) do { ++checks; if(!(x)) { std::printf("FAILED line %d: %s\n",__LINE__,#x); std::exit(2); } } while(0)

namespace test {
constexpr Entity lead{7,601}, bike{8,602}, carrier{9,603}, buddy{10,604};
constexpr I money=0xE56B6D02, bills=0xA778EE21;
constexpr int player=4, cargo=12;
constexpr uint32_t standard=0x8C703474;
uint8_t car[0x110]{},model[0x450]{},tags[0x900]{},registry[0x50]{},list[0x40]{};
uint8_t* image{};
uint8_t* record(const void* ptr) { return *static_cast<const Vehicle*>(ptr)==bike ? car:nullptr; }
uint8_t* tag(uint32_t) { return tags; }
uint64_t index(uint32_t,uint64_t,uint32_t,uint32_t k) { CHECK(k==kNotForBoot); return 41; }
template<class T> void write(void* dst,size_t off,const T& t) { std::memcpy(static_cast<uint8_t*>(dst)+off,&t,sizeof(t)); }
struct Prop { Object o; Vehicle parent; Vector3 at,turn; bool physics=true,linked=false; float flatten{}; };
constexpr U sfb=0x074C429DDE950BC5;
constexpr Vector3 sfbSeat{0,-.716f,.478f}; // SFB 1000 seat fixture
std::map<U,Prop> props;
std::map<std::pair<int,I>,Item> inv;
std::map<std::pair<int,I>,std::vector<I>> tree;
int tasks{},transfers{},deletes{},attaches{},spawns{},mode{},mWait{},waits{};
uint64_t taskStarted{};
int warnings{},requests{};
I button{};
float heading{},speed{};
bool linked{},dead{},switching{},onBike{},behind{},noBike{},armed{},visible=true;
Vector3 me{0,-1.7f,0};
uint64_t fn{},args[32]{},ret[16]{};
int n{},uid=150;
constexpr I jewelry=0x8F07F1C7,realBag=0x970D49AE;
struct MoveTest {
    int calls{},verified{},delay{},limit{99},lost{},otherCalls{};
    int releases{},clean{},extraChildren{};
    bool refuseRemoval{},delayRemoval{},missingCount{},nullCount{};
    I released{};
    I source{},target{},count{},missing{},unknown{};
    U due{};
    bool reject{},keepEmpty{},unknownLead{},wrongInv{},pending{},other{};
} pack;
void log(const char* line) {
    if(std::strstr(line,"Packing verified")) ++pack.verified;
    if(std::strstr(line,"Empty bag removed.")) ++pack.clean;
}
void put(U x) { CHECK(n<32); args[n++]=x; }
void init(U hash) {
    CHECK(hash==packing::kSlotCount || std::find(std::begin(required),std::end(required),hash)!=std::end(required) ||
        std::find(std::begin(packing::optional),std::end(packing::optional),hash)!=std::end(packing::optional));
    fn=hash;
    n=0;
    std::memset(ret,0,sizeof ret);
    std::memset(args,0,sizeof args);
}
template<class T> T get(int i) {
    CHECK(i+int((sizeof(T)+7)/8)<=n);
    T t{};
    std::memcpy(&t,args+i,sizeof t);
    return t;
}
template<class T> U* answer(T value) { std::memcpy(ret,&value,sizeof value); return ret; }
template<class T> T* ptr(int i) { CHECK(args[i]!=0 && !(args[i]&15)); return reinterpret_cast<T*>(args[i]); }
Guid id(I v) { return Guid{{v,0xCCDD,0x8273,0xFFFFFFFE}}; }
Item& make(int ledger,I v,I parent,I type,I slot,int64_t count=1) {
    auto& t=inv[{ledger,v}];
    t={};
    t.item=type; t.slot=slot; t.guid=id(v);
    write(&t,0x30,count);
    if(parent) {
        auto& root=inv.at({ledger,parent});
        write(&t,0x14,root.guid);
        tree[{ledger,parent}].push_back(v);
        ++root.children;
    }
    return t;
}
void retire(int ledger,I v) {
    if(!inv.contains({ledger,v})) return;
    auto kids=tree[{ledger,v}];
    for(auto x:kids) retire(ledger,x);
    const auto parent=inv.at({ledger,v}).parent[0];
    if(parent) {
        std::erase(tree.at({ledger,parent}),v);
        --inv.at({ledger,parent}).children;
    }
    inv.erase({ledger,v});
    tree.erase({ledger,v});
}
void loadBag(I v,int slot,int64_t cash=1200) {
    make(cargo,v,21,standard,kPlaces[slot]);
    if(cash) {
        make(cargo,v+1,v,money,kLootSlot,cash);
        make(cargo,v+2,v,bills,kLootSlot,37);
    }
}
void commitMove() {
    if(!pack.pending || fakeTime<pack.due) return;
    pack.pending=false;
    auto& src=inv.at({cargo,pack.source});
    const I type=src.item,from=src.parent[0];
    const auto rest=quantityOf(src)-pack.count;
    CHECK(rest>=0 && from!=pack.target);
    if(rest) write(&src,0x30,rest);
    else retire(cargo,pack.source);
    if(!pack.keepEmpty && !inv.at({cargo,from}).children) retire(cargo,from);
    const auto count=int64_t{pack.count}-pack.lost;
    for(auto key:tree[{cargo,pack.target}]) {
        auto& dst=inv.at({cargo,key});
        if(dst.item==type) { write(&dst,0x30,quantityOf(dst)+count); return; }
    }
    if(count) make(cargo,I(++uid),pack.target,type,kLootSlot,count);
}
uint8_t* mapFixture{};
int legacyDeleted{},paints{},added{},removed{},forwarded{},letterRemovals{};
bool deferredRemoval{};
I denyModifier{};
U* call() {
    const auto e=n>=2 ? get<Entity>(0):Entity{};
    switch(fn) {
    case 0x22EA7656CB8B9604: CHECK(get<int>(0)==752); return answer(true);
    case 0xB2EC30A6FF121772: CHECK(get<int>(0)==752); ++legacyDeleted; return ret;
    case 0x7D0DA88AD501AD08: return answer(true);
    case 0x3F960D8D8DCAAD87: CHECK(get<I>(0)==0x45EEBD7D && get<int>(1)==3); return answer(true);
    case 0xCB9B2320262E3240: CHECK(e==bike && get<I>(2)==0x45EEBD7D); return answer(true);
    case 0x889D0264BB249D8D: CHECK(e==bike && get<I>(2)==0x45EEBD7D); return answer(0x45678912u);
    case 0x40E921D099D2C9B5: case 0xC2873E904FA62842: {
        const auto mod=get<I>(1);
        CHECK(mapFixture && n==2 && get<I>(0)==0x108 && (mod==badges::kModifier || badges::initial(mod)));
        if(denyModifier==mod) return ret;
        auto* mods=reinterpret_cast<I*>(at64(mapFixture,0x48));
        auto count=at32(mapFixture,0x44);
        const auto at=std::find(mods,mods+count,mod);
        if(fn==0x40E921D099D2C9B5) {
            CHECK(count<4 && at==mods+count);
            mods[count++]=mod;
            if(mod==badges::kModifier) ++added;
        } else {
            CHECK(at!=mods+count);
            std::move(at+1,mods+count,at);
            mods[--count]=0;
            if(mod==badges::kModifier) ++removed;
            if(badges::initial(mod)) ++letterRemovals;
        }
        write(mapFixture,0x44,count);
        return answer(!(deferredRemoval && fn==0xC2873E904FA62842));
    }
    case 0x397CA033246E825A: return answer(0x64CB58DAu);
    case 0x6471F11FF69D8A77: return answer(lead);
    case 0x0430B50DC8065BD9: case 0xB7CB1BED799F158E: return answer(visible);
    case 0xAD6886E212DF34E0: return answer(switching);
    case 0x6F9A64F38E2B40A7: case 0x5729033625EDA6F2: case 0xFDF92E7C584EED5A: return ret;
    case 0xD1F0E9882BD42914: return answer(e==lead || (e==bike && !noBike) || (e==carrier && armed) || props.contains(e.a));
    case 0x6DEF2C9A2589560C: return answer(e==bike ? at64(model,kModelKey) : props.contains(e.a)?racks::kBagModel:0);
    case 0x7736AFC7CCE82124: case 0x18AFB44582A4E077: return answer(dead);
    case 0x6C660BB25792A0F9: return answer(e==lead ? me:Vector3{});
    case 0x91D0AAF83DCF226A: return answer(heading);
    case 0x5ACC207E04945AEF: return answer(speed);
    case 0xE2DA35F466854298: return answer(onBike);
    case 0x27C85A0306D96E51: case 0xA89B909E4BE89767: return ret;
    case 0xE5D157829F6B52FE: return answer(onBike?bike:Entity{});
    case 0x8F49AC9944BF22DD: return answer(get<int>(2)==-1 ? (onBike?lead:Entity{}) : (behind?buddy:Entity{}));
    case 0xC2AFEF69CD5E1C47: return answer(Entity{46,8});
    case packing::kCharacter: return answer(pack.unknownLead ? 123u:0x072B3FF4u);
    case packing::kTags:
        CHECK(n==5 && args[2]==19 && !args[4] && ptr<I>(1)[8]==0x57ADE6F1);
        if(args[0]==pack.unknown) return ret;
        *ptr<I>(3)=args[0]==money ? 8u:args[0]==bills ? 13u:5u;
        return answer(true);
    case packing::kMaxCount:
        CHECK(n==3 && args[1]==kLootSlot && !args[2]); return answer(pack.limit);
    case 0x9351E011CE38F58E: return answer(lead);
    case 0xF863094301664992: CHECK(args[1]==kButtonX); ++mWait; return ret;
    case 0xE224B6D0A7FBE8EF: return answer(args[1]==button);
    case kIsBike: case kIsBicycle: return ret;
    case kFirstCarried: return answer(armed ? carrier:Entity{});
    case kItemOnEntity: {
        if(e==bike && linked) { *ptr<int>(2)=player; *ptr<Guid>(3)=id(5); }
        if(e==carrier && armed) { *ptr<int>(2)=player; *ptr<Guid>(3)=id(10); }
        if(props.contains(e.a) && props[e.a].linked) *ptr<Guid>(3)=id(555);
        return ret;
    }
    case kLinkItem:
        CHECK(get<Entity>(1)==bike);
        linked=ptr<Guid>(3)->valid();
        return ret;
    case kInventoryFromPed: return answer(player);
    case kInventoryFromVehicle: return answer(pack.wrongInv ? player:cargo);
    case packing::kSlotCount: {
        CHECK(n==3 && args[0]==cargo && args[2]==kLootSlot);
        auto key=std::make_pair(cargo,ptr<Guid>(1)->w[0]);
        CHECK(inv.at(key).guid==*ptr<Guid>(1));
        if(pack.nullCount) return nullptr;
        return answer(int(tree[key].size())+pack.extraChildren);
    }
    case kRoot: ptr<Item>(1)->guid=id(args[0]==cargo?20:1); return ret;
    case kGetItem: case kGetChild: {
        auto key=std::make_pair(int(args[0]),ptr<Guid>(1)->w[0]);
        if(fn==kGetChild) {
            if(!tree.contains(key) || args[2]>=tree.at(key).size()) return ret;
            key.second=tree.at(key)[args[2]];
        }
        if(!inv.contains(key) || (fn==kGetItem && key.second==pack.missing)) return ret;
        *ptr<Item>(fn==kGetItem?2:3)=inv.at(key);
        return answer(true);
    }
    case kStorageTask: {
        const auto* data=ptr<uint8_t>(2);
        CHECK(e==lead && data[4]==3 && data[0x34]==2 && !std::memcmp(data+0x10,&bike,sizeof bike));
        ++tasks;
        taskStarted=fakeTime;
        return answer(true);
    }
    case kTransfer: {
        if(args[0]==cargo) {
            CHECK(n==7 && args[1]==cargo && args[3]>0 && args[5]==kLootSlot && !pack.pending);
            CHECK(!switching && !dead && visible && !noBike);
            std::memset(ptr<Guid>(6),0,32);
            pack.source=ptr<Guid>(2)->w[0]; pack.target=ptr<Guid>(4)->w[0];
            pack.count=static_cast<I>(args[3]);
            const auto& item=inv.at({cargo,pack.source});
            CHECK(item.slot==kLootSlot && quantityOf(item)>=pack.count && item.parent[0]!=pack.target);
            CHECK(inv.at({cargo,item.parent[0]}).parent[0]==21 && inv.at({cargo,pack.target}).parent[0]==21);
            if(pack.other) ++pack.otherCalls;
            ++pack.calls;
            if(pack.reject) return ret;
            pack.pending=true;
            pack.due=fakeTime+pack.delay;
            commitMove();
            return answer(true);
        }
        CHECK(tasks==1 && fakeTime-taskStarted>=kBagMovesMs);
        CHECK(n==7 && args[0]==player && args[1]==cargo && args[3]==1 && args[5]==kFirstPlace);
        CHECK(*ptr<Guid>(2)==id(10) && *ptr<Guid>(4)==id(21));
        ++transfers;
        if(mode==3) return ret;
        loadBag(30,0,mode==4?99:1200);
        if(mode!=5) retire(player,10);
        return answer(true);
    }
    case kDeleteCarriable: CHECK(*ptr<Entity>(0)==carrier); ++deletes; armed=false; return ret;
    case 0x4F1ED7B7E7660CD7: case 0xD3651963B68394E5: CHECK(n==4); return answer(get<Vector3>(2));
    case 0x3893EDB145357016: return answer(args[2]==fit::boneId("seat_r")?2:-1);
    case 0xCB97E35A7D305AF1: return answer(at64(model,kModelKey)==sfb?sfbSeat:Vector3{0,-.52f,.36f});
    case 0x2FAB58182347222A:
        if(args[0]==racks::kBagModel) { *ptr<Vector3>(1)={-.33f,-.13f,-.19f}; *ptr<Vector3>(2)={.33f,.13f,.19f}; }
        else *ptr<Vector3>(1)={-.4f,-1.2f,-.3f};
        return ret;
    case 0x5CE1AA79C886F927: CHECK(n==8); return ret;
    case 0xF6BAC47309907DF6: CHECK(n==5 && !args[2]); props.at(e.a).physics=false; return ret;
    case racks::kAttach: {
        CHECK(n==14 && !args[4] && !args[9] && !args[10] && !args[11] && !args[12] && args[13]==2);
        auto& o=props.at(e.a);
        o.parent=get<Entity>(2); o.at=get<Vector3>(5); o.turn=get<Vector3>(7);
        CHECK(o.parent==bike && !o.physics);
        ++attaches;
        return ret;
    }
    case racks::kAttached: return answer(props.at(e.a).parent==get<Entity>(2));
    case 0x75A99B7EA928EC77: return answer(props.at(e.a).parent);
    case racks::kLook:
        CHECK(n==5 && args[2]==racks::kEffect && args[3]==racks::kFill);
        props.at(e.a).flatten=get<float>(4);
        return ret;
    case racks::kDeleteEntity: CHECK(props.erase(ptr<Entity>(0)->a)==1); return ret;
    case 0xF7D1A79123E63D77: return ret;
    case 0x3D4E6E6637D30DF7: return answer(19);
    case 0x73B5B7451EC9235D: return answer(2026);
    case 0x86154E53D2BB1703: case 0x3ABB7F5A20D02869: case 0x47DC2440B1E9DDCE: case 0x9D4A0F7F49EFE541: return answer(11);
    default: std::printf("Unmocked call %016llx\n",fn); std::exit(3);
    }
}
BOOL spawn(U key,Vector3 at,Object* obj) {
    CHECK(key==racks::kBagModel && at.y<-.3f);
    ++spawns;
    if(mode==8) return FALSE;
    *obj={U(++uid),2};
    props[obj->a]={*obj,{},at,{}};
    if(mode==9) retire(cargo,30);
    if(mode==10) noBike=true;
    return TRUE;
}
void wait(DWORD ms) {
    fakeTime+=ms?ms:20;
    if(++waits!=2) return;
    if(mode==1) switching=true;
    if(mode==2) me={0,6,0};
    if(mode==6) loadBag(45,0);
    if(mode==7) write(&inv.at({player,11}),0x30,int64_t{400});
}
void reset(const fit::Profile& p=fit::bikes[3]) {
    racks::clearAll();
    props.clear(); inv.clear(); tree.clear();
    tasks=transfers=deletes=attaches=spawns=mode=mWait=waits=0;
    pack={};
    packing::state={};
    linked=dead=switching=onBike=behind=noBike=false;
    speed=heading=0; armed=visible=true; button=0;
    me={0,-1.7f,0};
    g_given={};
    g_unlinked={};
    g_walk={}; g_notes.clear(); g_carried.clear(); forgetOwn();
    g_decided=true;
    std::memset(tags,0,sizeof tags);
    std::memset(model,0,sizeof model);
    write(model,kModelKey,p.key);
    g_sizedCount=0; sizeOf(model);
    g_bikeCount=1; g_bikes[0]=bike; buttons={};
    make(player,1,0,1,2);
    make(player,5,1,3,4);
    make(player,10,1,standard,0x2A0DE6F6);
    make(player,11,10,money,kLootSlot,1200);
    make(player,12,10,bills,kLootSlot,37);
    make(cargo,20,0,123,123);
    make(cargo,21,20,settings.storageClass(),kTrunkSlot);
    CHECK(give(bike));
}
void geometry() {
    std::set<U> models;
    std::mt19937 rand(241);
    std::uniform_real_distribution<float> f(-1,1);
    for(const auto& p:fit::bikes) {
        CHECK(models.insert(p.key).second && fit::profile(p.key).key==p.key);
        for(int i=0;i<500;++i) {
            fit::Geometry g{{.155f*f(rand),-.5f+.45f*f(rand),.31f+.46f*f(rand)},
                {0,-.8f+.4f*f(rand),0},-1.1f+.34f*f(rand),.14f+.05f*f(rand),.32f+.08f*f(rand)};
            std::array<float,8> hits;
            for(float& x:hits) x=.125f+.055f*f(rand);
            hits[0]=i&1 ? NAN:22;
            hits[1]=-.5f;
            auto a=fit::clear(fit::base(p,g,false),p,g.halfDepth,hits);
            auto b=fit::clear(fit::base(p,g,true),p,g.halfDepth,hits);
            for(const auto& pose:{a,b}) {
                CHECK(pose.position(0).x<0 && pose.position(1).x==-pose.position(0).x);
                CHECK(pose.x>.16f && pose.x<.57f && pose.y<-.36f && pose.y>-.95f);
                CHECK(pose.z>.09f && pose.z<.43f);
                const auto l=pose.rotation(0),r=pose.rotation(1);
                CHECK(l.z==-r.z && l.y==-r.y && l.x==r.x && l.x<0 && r.y>=0);
                CHECK(pose.cloth.flatten>.10f && pose.cloth.flatten<.40f);
            }
            CHECK(b.x>=a.x && b.y<=a.y && b.z>=a.z);
        }
        if(p.cut==fit::box || p.cut==fit::tour) {
            std::array<float,8> hits{.40f,0,.405f,.41f,0,0,.4f,.12f};
            CHECK(fit::clear(fit::base(p,{},false),p,.128f,hits).x>=.53f);
        }
    }
    CHECK(models.size()==19);
    std::printf("Geometry: %zu model keys, 9500 paired seat, width and passenger trials.\n",models.size());
}
void sportFit() {
    const auto& p=fit::profile(sfb);
    // Recorded seat and old mount. Simulate a regular tail, two exhaust
    // outliers, a full-width collision hull and missing collision data.
    const fit::Geometry g{sfbSeat,{},-1.2f,.13f,.33f};
    const auto base=fit::base(p,g,false);
    std::array<float,8> hits{};
    hits.fill(.140f);
    const auto plain=fit::clear(base,p,g.halfDepth,hits);
    hits[4]=.27f; hits[5]=.29f;
    CHECK(fit::clear(base,p,g.halfDepth,hits)==plain);
    const auto two=fit::clear(fit::base(p,g,true),p,g.halfDepth,hits);
    CHECK(two.x>plain.x && two.y<plain.y && two.z>plain.z);
    hits.fill(.275f);
    const auto wide=fit::clear(base,p,.2f,hits);
    for(auto pose:{base,plain,wide}) {
        CHECK(pose.x>=.239f && pose.x<=.269f && std::abs(pose.y+.734f)<.001f);
        CHECK(std::abs(pose.z-.330f)<.001f && pose.cloth.flatten==.30f);
        CHECK(.321f-pose.x>.05f && -.625f-pose.y>.10f && .365f-pose.z>.03f);
        // Project the zipper and the upper seam with rotation order 2.
        for(int i:{0,1}) {
            const auto v=pose.rotation(i);
            const float topX=std::sin(v.z)*std::sin(v.x)*std::cos(v.y)+std::cos(v.z)*std::sin(v.y);
            const float tailRise=std::abs(std::cos(v.x)*std::sin(v.y))*g.halfLength;
            CHECK(topX*pose.position(i).x<0 && std::sin(v.z)*std::sin(v.y)>0);
            CHECK(tailRise>.035f && tailRise<.055f);
        }
    }
    CHECK(fit::clear(base,p,NAN,{.44f,.45f,NAN})==base);
    std::printf("SFB 1000 fit: old 0.321 -0.625 0.365, sample %.3f %.3f %.3f, wide %.3f, paired tilt OK.\n",
        plain.x,plain.y,plain.z,wide.x);
}
void interactions() {
    reset();
    Vehicle found{};
    CHECK(findBike(me,g_bikes,1,found) && found==bike);
    for(int i=0;i<32;++i) {
        heading=i*.19634954f;
        const Vector3 back{1.5f*std::sin(heading),-1.5f*std::cos(heading),0};
        CHECK(findBike(back,g_bikes,1,found));
        CHECK(!findBike({-back.x,-back.y,0},g_bikes,1,found));
        CHECK(!findBike({back.x,back.y,2},g_bikes,1,found));
    }
    heading=0;
    speed=.9f; CHECK(!findBike(me,g_bikes,1,found)); speed=0;
    onBike=true; CHECK(!findBike(me,g_bikes,1,found)); onBike=false;
    dead=true; CHECK(!findBike(me,g_bikes,1,found)); dead=false;
    CHECK(!isMotorbike(0x8EA8FC103C513F9A) && !isMotorbike(0x3CBD42C50F146E14) && !isMotorbike(42));
    CHECK(at32(model,kStorageClass)==settings.storageClass());
    CHECK(at32(tags,kTagBits+4)==512 && (model[kMenuFlags]&kOpenLoadSpace));
    lendBack();
    CHECK(!at32(tags,kTagBits+4) && !model[kMenuFlags]);
    sizesBack();
    CHECK(at32(model,kStorageClass)==0);
    write(model,kStorageClass,42u);
    sizeOf(model);
    CHECK(!give(bike) && at32(model,kStorageClass)==42);
    reset();
    linked=true;
    unlink(bike);
    CHECK(!linked && g_unlinked.on && isOwn(bike));
    loadBag(30,0);
    minding(true);
    CHECK(g_notes.at(textOf(id(5))).size()==1);
    linkBack();
    CHECK(linked && !g_unlinked.on && isOwn(bike));
    CHECK(holdsBags(bike));
    CHECK(racks::tick(me) && props.size()==1);
    std::puts("Rear approach, seat checks, direct access, capacity and registration OK.");
}
void loadout() {
    g_isBikeOriginal=[](NativeCall* c){ *c->answer=1; };
    auto* host=reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr));
    auto scriptQuery=[](U modelKey) {
        U result=0;
        NativeCall callFrame{&modelKey,&result,1};
        isBikeAnswer(&callFrame);
        return result;
    };
    g_gameImage=host;
    for(const auto& profile:fit::bikes) {
        reset(profile);
        armed=false;
        g_itemsHook=true;
        syncItems();
        CHECK(scriptQuery(profile.key)==1); // unregistered
        linked=true;
        syncItems();
        CHECK(scriptQuery(profile.key)==0); // directly at an empty registered bike
        settings.itemsWheel=false;
        syncItems();
        CHECK(scriptQuery(profile.key)==1);
        settings.itemsWheel=true;
        syncItems();
        CHECK(scriptQuery(profile.key==sfb ? fit::bikes[0].key:sfb)==1);
        g_gameImage=image; // the caller is now an external module
        CHECK(scriptQuery(profile.key)==1);
        g_gameImage=host;
        unlink(bike);
        CHECK(g_unlinked.on && !linked);
        syncItems();
        CHECK(scriptQuery(profile.key)==0);
        loadBag(30,0); loadBag(40,1);
        syncItems();
        CHECK(scriptQuery(profile.key)==0 && full(bike));
        linkBack();
        releaseTarget();
        CHECK(scriptQuery(profile.key)==1 && !g_wheelModel.load());
    }
    reset(fit::profile(sfb));
    linked=true;
    g_itemsHook=false;
    syncItems();
    CHECK(scriptQuery(sfb)==1);
    g_itemsHook=true;
    unlink(bike); // acquire() switches to physical storage before the first transfer
    minding(true);
    CHECK(g_unlinked.on && g_ownNow && g_ownNow->ready);
    syncItems();
    CHECK(scriptQuery(sfb)==0);
    stow();
    CHECK(tasks==1 && transfers==1 && scriptQuery(sfb)==1);
    syncItems();
    CHECK(scriptQuery(sfb)==0);
    linkBack();
    releaseTarget();
    g_itemsHook=false;
    g_isBikeOriginal=nullptr;
    g_gameImage=nullptr;
    std::puts("LB Items: all 19 personal bikes empty/full, linkage, other models, external calls, stow and release OK.");
}
void inventory() {
    for(int fault=0;fault<=7;++fault) {
        reset();
        mode=fault;
        stow();
        const bool sent=fault==0 || fault==3 || fault==4 || fault==5;
        CHECK(transfers==int(sent));
        CHECK(deletes==int(!fault));
        if(!fault) {
            CHECK(!armed && inv.at({cargo,21}).children==1);
            CHECK(quantityOf(inv.at({cargo,31}))==1200 && quantityOf(inv.at({cargo,32}))==37);
        }
    }
    reset();
    loadBag(30,0);
    CHECK(!full(bike));
    stow(); CHECK(!deletes && !transfers);
    loadBag(40,1);
    CHECK(full(bike));
    stow(); CHECK(!deletes && !transfers);
    buttons={fakeTime,bike};
    button=kButtonX;
    controls(fakeTime);
    CHECK(mWait==1 && !transfers);
    controls(fakeTime);
    CHECK(mWait==1); // bag list is not blocked
    std::vector<BagNote> notes;
    CHECK(bagsIn(cargo,inv.at({cargo,21}),notes) && notes.size()==2);
    CHECK(notes[0].loot.size()==2 && notes[1].loot.size()==2);
    Notes a{{textOf(id(5)),notes}},b;
    const auto row=lineOf(a);
    CHECK(notesOf(row,b) && lineOf(b)==row);
    CHECK(!notesOf(row+";"+row.substr(row.find('=')+1),b));
    CHECK(!notesOf(row+"|"+row,b));
    CHECK(!notesOf(row+"!",b));
    CHECK(!notesOf(row.substr(0,row.size()-2)+"-5",b));
    CHECK(!notesOf("not a record",b));
    inv.at({cargo,40}).slot=kPlaces[0];
    CHECK(!bagsIn(cargo,inv.at({cargo,21}),notes));
    inv.at({cargo,40}).slot=kPlaces[1];
    inv.at({cargo,41}).rest[0]=1;
    CHECK(!bagsIn(cargo,inv.at({cargo,21}),notes));
    inv.at({cargo,41}).rest[0]=0;
    make(cargo,50,21,standard,0x56FC23D3);
    CHECK(!bagsIn(cargo,inv.at({cargo,21}),notes));
    racks::Slots slots{};
    CHECK(!racks::slots(bike,slots));
    g_prints[101]={{23,0},{16,1},{34,2}};
    CHECK(!momentOf(101,12) && momentOf(101,20)->line==1 && momentOf(101,33)->line==0 && !momentOf(103,64));
    g_prints.clear();
    g_carried={idOf(id(30))};
    CHECK(carries(textOf(id(30))) && !carries(textOf(id(40))));
    std::puts("First transfer, changed player/range/quantity, denial, wrong totals, 2-slot cap, journal checks OK.");
}
void registeredStow() {
    reset(fit::profile(sfb));
    linked=true;
    unlink(bike);
    minding(true);
    CHECK(g_ownNow && g_ownNow->ready && isOwn(bike) && g_notes.at(textOf(id(5))).empty());
    uint8_t prompts[0xc10]{},lid[0xa0]{},action[0xa0]{};
    auto* a=action+0;
    write(image,kPromptsRva,prompts+0);
    write(prompts,0xbf4,I{1}); write(prompts,0xbf8,&a);
    write(lid,0x24,kOpenClose);
    lid[0x8c]=0x82;
    uint8_t second[0xa0]{};
    write(second,0x24,kOpenClose); second[0x8c]=0x20;
    write(prompts,0xac,I{3}); write(prompts,0xb0,lid+0); write(prompts,0xb8,action+0);
    write(prompts,0xc0,second+0);
    write(action,0x24,kStowBag);
    lockGame=unlockGame=[](void*){};
    controls(fakeTime);
    CHECK(lid[0x8c]==0x86 && second[0x8c]==0x26 && !action[0x8c]);
    CHECK(!transfers);
    button=kButtonX;
    fakeTime+=3300;
    controls(fakeTime);
    CHECK(tasks==1 && transfers==1 && deletes==1 && !armed);
    CHECK(!inv.contains({player,10}) && inv.at({cargo,21}).children==1);
    CHECK(quantityOf(inv.at({cargo,31}))==1200 && quantityOf(inv.at({cargo,32}))==37);
    minding(true);
    const auto& saved=g_notes.at(textOf(id(5)));
    CHECK(saved.size()==1 && saved.front().slot==kFirstPlace && saved.front().loot.size()==2);
    CHECK(racks::tick(me) && props.size()==1 && props.begin()->second.at.x<0);
    controls(fakeTime);
    CHECK(tasks==1 && transfers==1 && deletes==1);
    loadBag(40,1); // second bag comes from the game's own stow action
    minding(true);
    CHECK(saved.size()==2 && full(bike));
    CHECK(racks::tick(me) && props.size()==2 && props.rbegin()->second.at.x>0);
    linkBack();
    CHECK(linked && !g_unlinked.on && isOwn(bike));
    releaseTarget();
    CHECK(lid[0x8c]==0x82 && second[0x8c]==0x20 && !action[0x8c]);
    syncLid(true);
    write(lid,0x24,kStowBag);
    syncLid(false);
    CHECK(lid[0x8c]==0x86);
    write(image,kPromptsRva,U{});
    std::puts("Registered SFB 1000: direct X, no lid, first cash bag, single transfer, second slot and both mounts OK.");
}
SubmitResult simulateAdd(int ledger,const Guid& parent,I slot,I type,int count) {
    CHECK(count>=1 && count<=kMaxAddition && ledger==cargo);
    if(++requests==2 && mode==16) return SubmitResult::Refused;
    if(slot==kLootSlot) {
        CHECK(knownBag(inv.at({ledger,parent.w[0]}).item));
        for(auto child:tree[{ledger,parent.w[0]}]) {
            auto& x=inv.at({ledger,child});
            if(x.item==type) {
                write(&x,0x30,quantityOf(x)+count);
                return SubmitResult::Queued;
            }
        }
    } else CHECK(activePlace(slot) && parent==id(21) && knownBag(type) && count==1);
    make(ledger,200+requests,parent.w[0],type,slot,count);
    return SubmitResult::Queued;
}
void journal() {
    reset();
    vh::notice=[](const char*) { ++warnings; };
    g_noteFile=L"build\\journal-test-"+std::to_wstring(GetCurrentProcessId())+L".txt";
    { std::ofstream out(g_noteFile.c_str(),std::ios::trunc); CHECK(bool(out)); }
    loadBag(30,0,2345); loadBag(40,1,3456);
    ownBike(bike,id(5));
    minding<simulateAdd>(true);
    const auto key=textOf(id(5)),original=lineOf(g_notes);
    CHECK(g_notes.at(key).size()==2);
    auto scan=[] {
        for(int i=0;i<60;++i) {
            fakeTime+=200;
            walk();
            if(g_decided && !g_walk.going && g_walk.seen) return;
        }
        CHECK(false);
    };
    scan();
    CHECK(g_prints.size()==1 && g_lines.size()==1);
    closeNotes();
    g_lines.clear(); g_prints.clear(); g_lineOf.clear();
    retire(cargo,30); retire(cargo,40);
    loaded();
    loadJournal();
    CHECK(!journalFault && !g_decided && !g_ownNow);
    scan();
    CHECK(g_decided && lineOf(g_notes)==original);
    ownBike(bike,id(5));
    requests=0;
    minding<simulateAdd>(true);
    CHECK(g_ownNow->ready && !g_ownNow->refused && requests==11);
    CHECK(g_notes.at(key).size()==2 && g_notes.at(key)[0].slot==kPlaces[1]);
    std::map<I,int64_t> totals;
    for(auto& bag:g_notes.at(key)) for(auto& loot:bag.loot) totals[loot.item]+=loot.quantity;
    CHECK(totals[money]==5801 && totals[bills]==74);
    minding<simulateAdd>(true);
    CHECK(requests==11);
    forgetOwn(); ownBike(bike,id(5));
    minding<simulateAdd>(true); CHECK(requests==11);
    const auto copied=tree.at({cargo,21});
    for(auto i:copied) retire(cargo,i);
    Notes previous;
    CHECK(notesOf(original,previous));
    g_notes=previous;
    g_carried={idOf(id(30))};
    forgetOwn(); ownBike(bike,id(5)); requests=0;
    minding<simulateAdd>(true);
    CHECK(g_notes.at(key).size()==1 && g_notes.at(key)[0].slot==kPlaces[1] && requests==6);
    retire(cargo,tree.at({cargo,21}).front());
    g_notes=previous;
    g_carried.clear();
    forgetOwn(); ownBike(bike,id(5)); requests=0; mode=16;
    minding<simulateAdd>(true);
    CHECK(g_ownNow->refused && warnings==1 && lineOf(g_notes)==original);
    minding<simulateAdd>(true);
    CHECK(requests==2 && warnings==1);
    closeNotes();
    g_lines.clear(); g_prints.clear(); g_lineOf.clear();
    const std::string broken="B 0 -\nF 0000000000001234 invalid 10\n";
    { std::ofstream f(g_noteFile.c_str(),std::ios::trunc|std::ios::binary); f<<broken; }
    loadJournal();
    CHECK(journalFault && warnings==2);
    { std::ifstream f(g_noteFile.c_str(),std::ios::binary); std::string raw(std::istreambuf_iterator<char>(f),{}); CHECK(raw==broken); }
    journalFault=false; g_noteFile.clear();
    std::puts("Journal: actual file, inventory walk, two-bag restore, marked bills, live contents, carried duplicates, partial refusal and malformed input OK.");
}
void pairOfBags(I type=jewelry,int a=2,int b=2) {
    reset(fit::profile(sfb));
    armed=false;
    make(cargo,30,21,realBag,kPlaces[0]);
    make(cargo,31,30,type,kLootSlot,a);
    make(cargo,40,21,realBag,kPlaces[1]);
    make(cargo,41,40,type,kLootSlot,b);
}
SubmitResult simulateRemoval(int ledger,const Guid& engineId) {
    CHECK(ledger==cargo && !pack.pending && !switching && !dead && !noBike);
    CHECK(engineId.w[0]==0xCCDD && engineId.w[2]==0xFFFFFFFE && engineId.w[3]==0x8273);
    const auto v=engineId.w[1];
    const auto& b=inv.at({ledger,v});
    CHECK(b.parent[0]==21 && !b.children && knownBag(b.item) && quantityOf(b)==1);
    CHECK((tree[{ledger,v}].empty()));
    ++pack.releases;
    pack.released=v;
    if(pack.refuseRemoval) return SubmitResult::Refused;
    if(!pack.delayRemoval) retire(ledger,v);
    return SubmitResult::Queued;
}
void packFor(int ms) {
    for(int elapsed=0;elapsed<ms;elapsed+=200) {
        fakeTime+=200;
        commitMove();
        if(g_ownNow) minding(true);
        else if(linked) mindOwn(me);
        packing::tick<simulateRemoval>(lead,me,fakeTime);
    }
}
int64_t amount(I bag,I type) {
    int64_t total=0;
    for(auto key:tree[{cargo,bag}]) {
        const auto& item=inv.at({cargo,key});
        if(item.item==type) total+=quantityOf(item);
    }
    return total;
}
void autoPack() {
    const auto key=textOf(id(5));
    pairOfBags();
    linked=true;
    unlink(bike);
    minding(true);
    CHECK(racks::tick(me) && racks::tick(me) && props.size()==2);
    const auto before=g_notes.at(key);
    packFor(1600);
    CHECK(!pack.calls && before.size()==2 && before[0].loot[0].quantity==2 && before[1].loot[0].quantity==2);
    packFor(400);
    CHECK(pack.calls==1 && !pack.verified && packing::awaiting(bike) && g_notes.at(key)==before);
    releaseTarget(); linkBack();
    CHECK(linked && g_notes.at(key)==before);
    onBike=true;
    packFor(4200);
    CHECK(!packing::awaiting(bike) && pack.verified==1 && pack.calls==1 && !transfers && !deletes);
    CHECK(amount(30,jewelry)==4 && g_notes.at(key).size()==1 && g_notes.at(key)[0].loot[0].quantity==4);
    racks::tick(me);
    CHECK(props.size()==1);
    CHECK(quantityOf(inv.at({player,11}))==1200);
    onBike=false;
    unlink(bike);
    CHECK(!full(bike));
    // Reuse the freed slot. A subsequent mixture requires two distinct moves.
    make(cargo,50,21,realBag,kPlaces[1]); make(cargo,51,50,jewelry,kLootSlot,1); make(cargo,52,50,money,kLootSlot,1);
    packFor(7600);
    CHECK(pack.calls==3 && pack.verified==3 && amount(30,jewelry)==5 && amount(30,money)==1);
    CHECK(g_notes.at(key).size()==1 && !full(bike));
    Notes parsed;
    CHECK(notesOf(lineOf(g_notes),parsed) && parsed==g_notes);
    std::puts("SFB 1000: two 970D49AE bags with 2+2 imitation jewelry -> 4, relink, props, slot reuse and mixed loot OK.");

    pairOfBags();
    loaded();
    walk();
    CHECK(g_decided && !g_walk.loading);
    linked=true; unlink(bike); minding(true);
    g_noteFile=L"build\\packed-test-"+std::to_wstring(GetCurrentProcessId())+L".txt";
    { std::ofstream out(g_noteFile.c_str(),std::ios::trunc); CHECK(bool(out)); }
    const auto scan=[] {
        for(int i=0;i<60;++i) {
            fakeTime+=200;
            walk();
            if(g_decided && !g_walk.going && g_walk.seen) return;
        }
        CHECK(false);
    };
    scan();
    CHECK(g_lines.size()==1);
    packFor(5000);
    scan();
    CHECK(g_lines.size()==2 && g_prints.size()==1);
    closeNotes(); g_lines.clear(); g_prints.clear(); g_lineOf.clear();
    retire(cargo,30); packing::suspend(true); loaded();
    loadJournal(); scan();
    CHECK(!journalFault && g_notes.at(key).size()==1 && g_notes.at(key)[0].loot[0].quantity==4);
    requests=0;
    ownBike(bike,id(5)); minding<simulateAdd>(true);
    CHECK(requests==2 && !g_ownNow->refused && !full(bike));
    packFor(5000);
    CHECK(requests==2 && pack.calls==1 && amount(201,jewelry)==4 && g_notes.at(key).size()==1);
    closeNotes(); g_lines.clear(); g_prints.clear(); g_lineOf.clear(); g_noteFile.clear();
    std::puts("Journal: saved before and after packing, reloaded and restored only one combined 970D49AE bag.");

    pairOfBags();
    linked=true; unlink(bike); minding(true);
    packFor(2000); CHECK(pack.calls==1 && !pack.verified);
    make(cargo,50,21,realBag,kPlaces[1]);
    make(cargo,51,50,jewelry,kLootSlot,2);
    packFor(900);
    CHECK(pack.verified==1 && pack.calls==1 && g_notes.at(key).size()==2);
    packFor(5000);
    CHECK(pack.verified==2 && pack.calls==2 && amount(30,jewelry)==6 && g_notes.at(key).size()==1);
    std::puts("Third bag stowed before confirmation: 2+2+2 -> 6 with exactly two transfers.");

    for(int a=1;a<=20;++a) for(int b=1;b<=20;++b) {
        pairOfBags(money,a,b);
        packFor(5200);
        const auto x=amount(30,money),y=amount(40,money);
        CHECK(x+y==a+b && std::max(x,y)==std::min(a+b,20));
        CHECK(pack.calls==pack.verified && pack.calls==int(a<20 && b<20));
        CHECK(g_notes.empty() && !packing::state.stopped);
    }
    pairOfBags(money,7,5); pack.limit=8; packFor(7000);
    CHECK(pack.verified==1 && amount(30,money)==8 && amount(40,money)==4);
    pairOfBags(money,10,7);
    make(cargo,42,40,bills,kLootSlot,1);
    pack.keepEmpty=true;
    packFor(6000);
    CHECK(pack.verified==2 && amount(30,money)==17 && amount(30,bills)==1 && !full(bike));
    CHECK(pack.clean==1 && pack.released==40 && !inv.contains({cargo,40}) && !deletes && !packing::state.stopped);
    pairOfBags();
    releaseTarget(); onBike=true;
    packFor(5600);
    CHECK(pack.verified==1 && amount(30,jewelry)==4);
    std::puts("Standalone: all 400 bill pairs, overflows, native limits, retained empty container and riding OK.");

    for(int variant=0;variant<10;++variant) {
        pairOfBags();
        switch(variant) {
        case 0: pack.unknown=jewelry; break;
        case 1: pack.limit=0; break;
        case 2: pack.missing=41; break;
        case 3: inv.at({cargo,41}).rest[0]=1; break;
        case 4: inv.at({cargo,41}).slot=kFirstPlace; break;
        case 5: inv.at({cargo,41}).guid=id(31); break;
        case 6: pack.unknownLead=true; break;
        case 7: pack.wrongInv=true; break;
        case 8: linked=true; unlink(bike); g_ownNow->refused=true; break;
        case 9: switching=true; break;
        }
        packFor(7400);
        CHECK(!pack.calls && !packing::state.stopped);
    }
    pairOfBags(); packFor(1400);
    packing::interaction(fakeTime);
    packFor(1900); CHECK(!pack.calls);
    write(&inv.at({cargo,31}),0x30,int64_t{3});
    packFor(1300); CHECK(!pack.calls);
    packFor(3600); CHECK(pack.verified==1 && amount(30,jewelry)==5);
    pairOfBags(); pack.reject=true; packFor(15000);
    packing::suspend(false); packFor(7200);
    CHECK(pack.calls==1 && !pack.verified && !packing::state.stopped);
    pack.reject=false; write(&inv.at({cargo,41}),0x30,int64_t{1});
    packFor(5800); CHECK(pack.calls==2 && pack.verified==1 && amount(30,jewelry)==3);
    pairOfBags(); pack.delay=3900; packFor(8000);
    CHECK(pack.verified==1 && pack.calls==1 && amount(30,jewelry)==4);
    for(int discrepancy:{-1,1}) {
        const auto priorWarnings=warnings;
        pairOfBags(); linked=true; unlink(bike); minding(true);
        const auto trusted=g_notes;
        pack.lost=discrepancy; packFor(16000);
        CHECK(pack.calls==1 && !pack.verified && packing::state.stopped && g_notes==trusted && warnings==priorWarnings+1);
    }
    pairOfBags(); pack.delay=1800; packFor(2000);
    CHECK(pack.pending);
    packing::suspend(true); releaseTarget(); packFor(6000);
    CHECK(!packing::state.pending && pack.calls==1 && !pack.verified);
    std::puts("Invalid records, stale IDs, story guards, failed restoration, X, delayed/rejected/corrupt results and reload OK.");
}
void emptyBags() {
    constexpr I marked=0x0E75D177;
    const auto key=textOf(id(5));
    // The observed bike: the first bag empties into the second. Both
    // are 970D49AE and the game leaves the first GUID in its slot.
    pairOfBags(jewelry,2,7);
    make(cargo,42,40,marked,kLootSlot,2);
    linked=true; unlink(bike); minding(true);
    pack.keepEmpty=true;
    pack.delayRemoval=true;
    CHECK(racks::tick(me) && racks::tick(me) && props.size()==2);
    const auto right=props.rbegin()->first;
    for(int i=0;i<17;++i) {
        packFor(200);
        CHECK(!racks::tick(me));
    }
    CHECK(pack.calls==1 && pack.verified==1 && pack.releases==1 && pack.released==30 && packing::awaiting(bike));
    CHECK(amount(40,jewelry)==9 && amount(40,marked)==2 && amount(30,jewelry)==0);
    CHECK(!racks::tick(me) && props.size()==1 && props.contains(right));
    CHECK(full(bike) && g_notes.at(key).size()==1 && g_notes.at(key).front().slot==kPlaces[1]);
    const auto saved=lineOf(g_notes);
    CHECK(saved==key+"=334BDC73,970D49AE,"+textOf(id(40))+",0E75D177*2,8F07F1C7*9");
    retire(cargo,30);
    packFor(1200);
    CHECK(pack.clean==1 && !packing::awaiting(bike) && !full(bike) && !transfers && !deletes);
    CHECK(tree.at({cargo,21}).size()==1 && tree.at({cargo,21}).front()==40);
    CHECK(quantityOf(inv.at({player,11}))==1200 && amount(40,jewelry)==9 && amount(40,marked)==2);
    loadBag(60,0);
    CHECK(full(bike) && racks::tick(me) && props.size()==2);
    std::puts("SFB 1000: 2+7 jewelry, 2 marked bill bundles, retained donor -> one physical entry, one prop, same $2540, reusable slot.");

    reset();
    const auto shell="4161789E,970D49AE,"+textOf(id(30));
    const auto old=saved+";"+shell;
    CHECK(notesOf(old,g_notes) && lineOf(g_notes)==saved && g_notes.at(key).size()==1);
    ownBike(bike,id(5)); requests=0;
    minding<simulateAdd>(true);
    CHECK(requests==3 && !g_ownNow->refused && !full(bike) && inv.at({cargo,21}).children==1);
    CHECK(amount(201,jewelry)==9 && amount(201,marked)==2 && inv.at({cargo,201}).slot==kPlaces[1]);
    CHECK(racks::tick(me) && props.size()==1);
    Notes parsed;
    CHECK(notesOf(key+"="+shell,parsed) && lineOf(parsed)=="-");
    CHECK(!notesOf(key+"="+shell+";4161789E,970D49AE,"+textOf(id(40)),parsed));

    // Already empty on arrival, on either side or both, including a
    // non-mergeable remaining bag. Never classify it by price or weight.
    for(int mask=1;mask<=3;++mask) {
        pairOfBags();
        if(mask&1) retire(cargo,31);
        if(mask&2) retire(cargo,41);
        pack.unknown=jewelry;
        packFor(9400);
        const auto count=mask==3?0u:1u;
        CHECK(!pack.calls && pack.clean==2-int(count) && inv.at({cargo,21}).children==count);
        CHECK(amount(30,jewelry)+amount(40,jewelry)==2*count);
        racks::tick(me);
        CHECK(props.size()==count);
    }
    reset(); loadBag(30,0,0); packFor(6000);
    CHECK(pack.clean==1 && !inv.at({cargo,21}).children && props.empty());
    for(int i=0;i<12;++i) {
        pairOfBags();
        retire(cargo,41);
        switch(i) {
        case 0: pack.missing=40; break;
        case 1: pack.extraChildren=1; break;
        case 2: pack.missingCount=true; break;
        case 3: inv.at({cargo,40}).item=123; break;
        case 4: inv.at({cargo,40}).slot=kPlaces[0]; break;
        case 5: inv.at({cargo,40}).parent[0]=10; break;
        case 6: pack.wrongInv=true; break;
        case 7: inv.at({cargo,40}).guid=id(30); break;
        case 8: pack.unknownLead=true; break;
        case 9: write(&inv.at({cargo,40}),0x30,int64_t{2}); break;
        case 10: packFor(1200); make(cargo,41,40,jewelry,kLootSlot,4); pack.unknown=jewelry; break;
        case 11: pack.nullCount=true; break;
        }
        packFor(8000);
        CHECK(!pack.releases && !pack.calls && inv.at({cargo,21}).children==2);
    }
    for(int i=0;i<2;++i) {
        pairOfBags(); retire(cargo,41);
        pack.refuseRemoval=i==0; pack.delayRemoval=i!=0;
        packFor(16000);
        CHECK(pack.releases==1 && !pack.clean && !packing::awaiting(bike) && full(bike) && amount(30,jewelry)==2);
    }
    pairOfBags(); retire(cargo,41);
    packFor(2100);
    CHECK(pack.releases==1 && packing::awaiting(bike));
    loadBag(50,1); pack.unknown=jewelry;
    packFor(4500);
    CHECK(pack.clean==1 && pack.releases==1 && full(bike) && amount(50,money)==1200);
    std::puts("Legacy empty notes, both slots, late refill, failed reads, unsafe IDs, refusal, lost response and immediate slot reuse OK.");
}
void visuals() {
    for(const auto& p:fit::bikes) {
        reset(p);
        CHECK(!racks::tick(me) && props.empty());
        loadBag(30,0);
        CHECK(racks::tick(me) && props.size()==1);
        auto left=props.begin()->second;
        CHECK(left.at.x<0 && !left.physics && left.parent==bike);
        loadBag(40,1);
        CHECK(racks::tick(me) && props.size()==2 && spawns==2);
        auto right=props.rbegin()->second;
        CHECK(left.at.x==-right.at.x && left.at.y==right.at.y && left.turn.z==-right.turn.z);
        CHECK(left.turn.y==-right.turn.y && left.turn.x==right.turn.x && left.turn.x<0);
        CHECK(left.flatten==fit::shape(p.cut).flatten && right.flatten==left.flatten);
        if(p.key==sfb) {
            CHECK(std::abs(left.at.y+.734f)<.001f && std::abs(left.at.z-.330f)<.001f);
            CHECK(left.at.x==-.25f && left.turn.y<-.13f && right.turn.y>.13f);
        }
        props.begin()->second.flatten=0; // the game can overwrite this after spawn
        auto& order=tree.at({cargo,21});
        std::reverse(order.begin(),order.end());
        fakeTime+=450;
        CHECK(!racks::tick(me) && attaches==2 && spawns==2);
        CHECK(props.begin()->second.flatten==left.flatten);
        behind=true;
        CHECK(!racks::tick(me) && attaches==4 && spawns==2);
        CHECK(props.at(right.o.a).at.y<right.at.y && props.at(right.o.a).at.x>right.at.x);
        behind=false;
        CHECK(!racks::tick(me) && attaches==6 && spawns==2);
        props.at(right.o.a).parent={}; fakeTime+=680;
        CHECK(!racks::tick(me) && attaches==7 && spawns==2 && props.at(right.o.a).parent==bike);
        retire(cargo,30);
        CHECK(!racks::tick(me) && props.size()==1 && props.contains(right.o.a));
        CHECK(props.at(right.o.a).at.x==right.at.x);
        inv.at({cargo,40}).slot=kPlaces[0];
        CHECK(!racks::tick(me) && props.at(right.o.a).at.x==right.at.x);
        loadBag(60,1);
        CHECK(racks::tick(me) && props.size()==2 && props.at(right.o.a).at.x==right.at.x);
        retire(cargo,60);
        CHECK(!racks::tick(me) && props.size()==1 && props.contains(right.o.a));
        CHECK(!racks::tick({0,66,0}) && props.empty());
        CHECK(racks::tick(me) && props.size()==1);
        racks::afterReload();
        CHECK(props.empty());
        racks::clearAll();
        CHECK(racks::tick(me));
        retire(cargo,40);
        CHECK(!racks::tick(me) && props.empty());
    }
    for(int failure=8;failure<=10;++failure) {
        reset(); mode=failure; loadBag(30,0);
        CHECK(racks::tick(me) && props.empty());
        CHECK(!transfers && !deletes);
    }
    reset(); loadBag(30,0);
    CHECK(racks::tick(me));
    props.begin()->second.linked=true;
    racks::clearAll();
    CHECK(props.size()==1);
    reset(); loadBag(30,0); CHECK(racks::tick(me));
    dead=true; CHECK(!racks::tick(me) && props.empty());
    std::puts("Both sides on all 19 models: set/remove, order change, passenger, reattach, range, reload, wreck and spawn races OK.");
}
// The engine's personal vehicle map dictionaries use three different
// entry sizes. All backing arrays here are local, including the offers.
void mapValueTests() {
    namespace b=badges;
    namespace mv=b::card;
    reset(fit::profile(sfb));
    alignas(16) uint8_t bytes[0x4000]{};
    const auto at=[&](size_t o){ return bytes+o; };
    const U start=reinterpret_cast<U>(bytes);
    b::Heap h{start,sizeof bytes};
    constexpr I marked=0x0E75D177, cash=0x7C407083;
    auto* db=at(0x10);
    auto* offers=at(0x200);
    auto* costs=at(0x300);
    write(db,0x60,at(0x100));write(db,0x68,uint16_t{2});
    for(I i=0;i<2;++i) {
        auto* p=at(0x100+40*i);
        const auto item=i ? jewelry:marked;
        write(p,0,item); write(p,16,item);
        write(p,24,offers+i*96); write(p,32,uint16_t{2});
    }
    for(I i=0;i<4;++i) {
        auto* p=offers+48*i;
        write(p,16,costs+i*16); write(p,24,uint16_t{2});
        write(costs,16*i,cash); write(costs,16*i+4,std::array{400,1000,60,10}[i]);
        write(costs,16*i+8,I{0x1234}); write(costs,16*i+12,9000);
    }
    const U dbptr=reinterpret_cast<U>(db);
    CHECK(mv::bestCash(dbptr,marked)==1000 && mv::bestCash(dbptr,jewelry)==60);
    CHECK(!mv::bestCash(dbptr,realBag) && mv::bestCash(0,jewelry)<0);
    std::vector<BagNote> loot={{kPlaces[0],realBag,"a",{{marked,2}}},{kPlaces[1],realBag,"b",{{jewelry,9}}}};
    CHECK(mv::value(dbptr,loot)==2540);
    loot.push_back({kPlaces[9],realBag,"c",{{marked,1}}});
    CHECK(mv::value(dbptr,loot)==3540);
    loot.pop_back();
    loot.front().loot.push_back({jewelry,9}); loot.back().loot.clear();
    CHECK(mv::value(dbptr,loot)==2540);
    loot.front().loot.front().quantity=INT64_MAX;
    CHECK(mv::value(dbptr,loot)<0);
    loot.front().loot.clear();
    CHECK(mv::value(dbptr,loot)==0);

    const auto p=at(0x600);
    write(p,0x124,mv::owners[0]);
    auto dict=[&](size_t member,size_t offset,I width) {
        auto d=at(offset),a=d+0x40,r=d+0x80;
        write(p,member,d);write(d,8,a);write(d,16,r);
        write(d,32,mv::none);write(d,40,width==24 ? 0x40801u : 0x40803u);
        write(d,44,width==24 ? 0x80010u : width==16 ? 0x4000cu : 0x8000cu);
        for(auto* q:{a,r}) {
            write(q,0,g_base+0xABC4750); write(q,8,3u);write(q,12,3u);
            write(q,16,q==a ? 4u:width);
        }
        std::memset(a+40,0xff,12);
        return d;
    };
    auto add=[](uint8_t* d,I key,U data,I size) {
        const auto index=b::get<I>(reinterpret_cast<U>(d+24));
        auto row=d+0x80+40+index*size;
        auto hash=key&0x7fffffffu;
        auto link=d+0x40+40+4*(hash%3);
        write(row,0,hash);write(row,4,b::get<I>(reinterpret_cast<U>(link)));
        write(row,8,key);write(link,0,index);
        if(size==16) write(row,12,I(data)); else write(row,size-8,data);
        write(d,24,index+1);
        return row;
    };
    constexpr I serial=0x88A9AC95,other=0xA8FDD1F6;
    auto registrations=dict(0x18,0x900,24);
    auto markers=dict(0xe8,0xb00,16);
    auto cache=dict(0xf0,0xd00,20);
    add(registrations,other,start+0x1800,24);
    add(registrations,serial,start+0x1300,24);
    auto otherPoint=add(markers,mv::points[1],other,16);
    auto point=add(markers,mv::points[0],serial,16);
    auto carRow=add(cache,other,1160,20);
    auto entry=at(0x1300+0xb8);
    write(entry,0,id(5));write(entry,0x7c,serial);write(entry,0x88,sfb);
    mv::reset();
    auto& testBike=b::bikes[0];
    testBike={};
    testBike.item=id(5); testBike.wanted=true; testBike.amount=2000;
    CHECK(b::registration(h,reinterpret_cast<U>(entry),testBike));
    mv::Manager manager{};
    const auto source=reinterpret_cast<U>(p);
    CHECK(manager.open(h,source));
    CHECK(manager.match(h,mv::points[0])==&testBike && !manager.match(h,mv::points[1]));
    mv::update(h,true,100);
    auto read=[&](I key) {
        mv::Manager data{};
        CHECK(data.open(h,source));
        const auto row=data.values.find(key);
        return row ? b::get<int>(row+12):-1;
    };
    CHECK(mv::visible[0]==serial && !mv::visible[1] && read(serial)==2000 && read(other)==1160);
    // Replay the map's actual check order with the return slot aliasing the arguments.
    mv::original=[](NativeCall* call){*call->answer=0;};
    auto* oldImage=g_gameImage;
    g_gameImage=reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr));
    auto ask=[](I key,I flag) {
        U input[]={key,flag};
        NativeCall call{input,input,2};
        mv::status(&call);
        return input[0]!=0;
    };
    auto query=[&](I key) {
        for(auto flag:{7,8,9,7,8}) CHECK(!ask(key,flag));
        return ask(key,10);
    };
    CHECK(!ask(mv::points[0],10) && !query(mv::points[1]) && query(mv::points[0]));
    CHECK(mv::requested.exchange(false));
    CHECK(!ask(mv::points[0],7) && !ask(mv::points[0],8) && !ask(mv::points[0],10));
    mv::Query sequence{};
    for(auto flag:{7,8,9,7,8,10}) CHECK(!sequence.next(mv::points[0],flag,flag==9));
    testBike.amount=2540;
    mv::update(h,true,200);
    CHECK(read(serial)==2540 && read(other)==1160);
    mv::save();mv::reset();mv::resume();
    CHECK(mv::busy());
    mv::update(h,false,300);
    CHECK(read(serial)==-1 && read(other)==1160 && !query(mv::points[0]));
    mv::save();
    // Alternate owner and idle manager after a save reload. Verify the
    // entire path from the journal through registration and the UI cache.
    write(p,8,uint8_t{1});
    write(point,12,other);write(otherPoint,12,serial);
    write(image,0xABCE178,at(0));write(image,0xABCE1B0,U{sizeof bytes});
    write(image,mv::kDatabase,db);
    lockGame=unlockGame=[](void*){};
    mv::active=true;
    g_notes[textOf(id(5))]={{kPlaces[0],realBag,"a",{{marked,2}}},{kPlaces[1],realBag,"b",{{jewelry,9}}}};
    CHECK(b::collect(fakeTime));
    b::refresh(true,false,fakeTime);
    CHECK(!b::fault && !query(mv::points[0]) && query(mv::points[1]));
    CHECK(read(serial)==2540 && read(other)==1160);
    b::clear();
    CHECK(!mv::pending() && read(serial)==-1 && read(other)==1160);
    // The local trunk supersedes the older journal even while both exist.
    linked=true;
    loadBag(30,0,0);
    make(cargo,31,30,marked,kLootSlot,2);
    CHECK(racks::tick(me) && b::collect(fakeTime));
    CHECK(b::bikes[0].amount==2000);
    racks::clearAll();linked=false;
    g_notes.clear();mv::active=false;
    write(image,mv::kDatabase,U{});write(image,0xABCE178,U{});write(image,0xABCE1B0,U{});
    write(otherPoint,12,other);
    mv::reset();
    testBike={};
    testBike.item=id(5); testBike.wanted=true; testBike.amount=2540;
    CHECK(b::registration(h,reinterpret_cast<U>(entry),testBike));
    // A changed registration, another model or an invalid chain can't claim the card.
    write(point,12,other);mv::update(h,true,400);
    CHECK(!mv::busy() && read(serial)==-1 && read(other)==1160);
    write(point,12,serial);write(entry,0x88,U{123});mv::update(h,true,500);
    CHECK(!mv::busy() && read(serial)==-1);
    write(entry,0x88,sfb);write(carRow,4,I{0});
    CHECK(!manager.open(h,source));
    write(carRow,4,mv::none);CHECK(manager.open(h,source));
    // Exercise collisions, a full table, a non-tail removal, and reuse of a free entry.
    auto row=manager.values.insert(serial,0);
    CHECK(row && manager.values.insert(3,77) && !manager.values.insert(5,90));
    mv::reset();
    mv::update(h,true,600);
    CHECK(read(serial)==2540 && !mv::mine[0].inserted);
    mv::update(h,false,700);
    CHECK(read(serial)==0 && read(other)==1160 && read(3)==77);
    mv::reset();
    CHECK(manager.open(h,source));manager.values.erase(row);
    CHECK(read(serial)==-1 && read(3)==77);
    mv::update(h,true,800);
    CHECK(read(serial)==2540 && read(other)==1160 && read(3)==77);
    // A subsequent game update has priority, including an animal's separate price.
    mv::put(row+12,430);mv::put(row+16,20);
    mv::update(h,false,900);
    CHECK(read(serial)==430 && b::get<int>(row+16)==20);
    g_gameImage=oldImage;
    testBike={};mv::original=nullptr;mv::reset();
    std::puts("Simulated pause card, both riders, best cash offers, mixed bags, cache isolation and release.");
}

// Real row sizes, ID/model layout and motorcycle blip style from build 1794606036.
// All buffers are isolated. In particular no game, save or UI thread is used.
void markerTests() {
    namespace b=badges;
    reset(fit::profile(sfb));
    SetEnvironmentVariableA("SADDLEGEAR_WARDROBE","752");
    retireLegacyPrompt();
    retireLegacyPrompt();
    CHECK(legacyDeleted==1);
    alignas(16) uint8_t heap[0x3000]{},pool[0x40]{},pins[0x150*4]{};
    const auto at=[&](size_t o){ return heap+o; };
    write(image,0xABCE178,at(0));
    write(image,0xABCE1B0,U{sizeof heap});
    auto* app=at(0x100);
    auto* screen=at(0x480);
    auto* device=at(0x400);
    for(auto* obj:{app,screen,device}) {
        obj[8]=1;
        write(obj,12,obj==device ? b::phoneId:b::appId);
    }
    write(app,0x180,device); write(app,0x188,screen);
    write(screen,16,b::listPage);
    auto makeList=[&](size_t offset,size_t loc,I count,I stride) {
        auto* l=at(loc);
        auto* a=l+32;
        write(app,offset,l); write(l,8,a); write(l,16,count);
        write(a,0,g_base+0xABC4750); write(a,8,count); write(a,16,stride);
        return a+40;
    };
    auto* first=makeList(0xa8,0x600,1,64);
    auto* service=makeList(0xb8,0x700,1,64);
    auto* last=makeList(0xb0,0x800,2,64);
    auto* view=makeList(0xc0,0x900,5,8);
    auto row=[&](I i){return at(0x1000+0x60*i);};
    constexpr I serial=0x45678912;
    I index=0;
    for(auto* v:{first,service,last,last+64}) {
        write(v,0,serial+index); write(v,24,sfb);
        ++index;
    }
    constexpr b::Badge before{0xD1F6831A,0x41DD2EAF};
    for(I i=0;i<5;++i) {
        write(view,i*8,row(i)); write(row(i),8,i); write(row(i),24,b::kBike);
        write(row(i),32,before);
    }
    row(1)[0x30]=1;
    auto badge=[&](I i){return b::get<b::Badge>(reinterpret_cast<U>(row(i)+32));};
    auto* entry=at(0x1500);
    const Vector3 pos{-753.25f,658.1f,2.50f};
    write(entry,0,id(5)); write(entry,0x7C,serial); write(entry,0x88,sfb); write(entry,0x30,pos);
    I slots[4]{0x80000000,0x08000000,0x03000000,0x04000000};
    write(image,b::kBlips,pool+0); write(pool,0,pins+0);
    write(pool,8,I{0x150}); write(pool,12,I{4}); write(pool,40,slots+0);
    I mods[4]{b::kStyle,b::kJason,0,0};
    I others[4]{b::kStyle,b::kLucia,0,0};
    for(I i=1;i<=3;++i) {
        auto* pin=pins+0x150*i;
        write(pin,0x140,(i<<8)|(slots[i]>>24)); write(pin,0xc8,871u+i);
        write(pin,0x44,2u); write(pin,0x48,i==1 ? mods+0:others+0); write(pin,0x88,b::kStyle);
        write(pin,0x100,i==3 ? 0x682549AA:b::kBike);
        write(pin,0xd0,i==2 ? Vector3{20.f,5.f,1.f}:pos);
    }
    mapFixture=pins+0x150;
    b::notify=[](uintptr_t){ ++paints; };
    b::mapReady=true;
    b::rider::active=true;
    b::rider::original=[](uintptr_t,I,uintptr_t def){ CHECK(def==123); ++forwarded; };
    lockGame=unlockGame=[](void*){};
    auto tick=[&]{fakeTime+=300; b::tick(lead,fakeTime); CHECK(!b::fault);};
    auto& saved=g_notes[textOf(id(5))];
    saved.resize(2);
    tick();
    CHECK(paints==2 && badge(0)==b::wanted && badge(2)==before && badge(3)==before);
    CHECK(added==1 && !removed && b::ownCount==1);
    CHECK(at32(mapFixture,0x44)==2 && mods[0]==b::kStyle && mods[1]==b::kModifier);
    CHECK(b::owned[0].restore==b::kJason && others[1]==b::kLucia);
    auto apply=[&](uint8_t* pin,I modifier) {
        b::rider::append(reinterpret_cast<uintptr_t>(pin),modifier,123);
    };
    const auto once=letterRemovals;
    // Reproduce the live HUD's reapplication between 120 ms script ticks.
    for(int frame=0;frame<600;++frame) {
        apply(mapFixture,b::kJason);
        if(frame%8==0) tick();
        CHECK(!forwarded && letterRemovals==once && !mods[2] && mods[1]==b::kModifier);
    }
    apply(pins+0x2a0,b::kJason); // another bike
    apply(mapFixture,b::kModifier);
    apply(mapFixture,0x12345678);
    write(mapFixture,0x100,0x682549AAu); apply(mapFixture,b::kJason); // car
    write(mapFixture,0x100,b::kBike);
    write(mapFixture,0xC8,999u); apply(mapFixture,b::kJason); // recycled token
    write(mapFixture,0xC8,872u);
    write(mapFixture,0x140,0x109u); apply(mapFixture,b::kLucia); // recycled generation
    write(mapFixture,0x140,0x108u);
    write(mapFixture,0x44,1u); apply(mapFixture,b::kJason); // no bag
    write(mapFixture,0x44,2u);
    CHECK(forwarded==7);
    b::ownCount=0; b::loadPins();
    CHECK(b::ownCount==1 && b::owned[0].restore==b::kJason && b::owned[0].added);
    saved.resize(1); tick();
    CHECK(paints==2 && added==1 && !removed);
    saved.clear(); tick();
    CHECK(badge(0)==before && paints==4 && added==1 && removed==1);
    CHECK(at32(mapFixture,0x44)==2 && mods[1]==b::kJason);
    apply(mapFixture,b::kJason); CHECK(forwarded==8);
    std::puts("HUD: 600 attempted J additions, zero visible repeats, one removal, unrelated markers and empty bike untouched.");
    // The game can own the same overlay. Never remove it.
    mods[2]=b::kModifier;
    write(mapFixture,0x44,3u); write(row(0),32,b::wanted); first[56]=1;
    saved.resize(1); tick();
    CHECK(b::ownCount==1 && !b::owned[0].added && !b::changed && mods[1]==b::kModifier && !mods[2]);
    saved.clear(); tick();
    CHECK(removed==1 && badge(0)==b::wanted && mods[1]==b::kModifier && mods[2]==b::kJason);
    first[56]=0; write(row(0),32,before);
    // A rebuild can move the registered bike. Ignore broken lists, repairs
    // and impound notices even with an otherwise matching registration.
    write(first,0,serial+90); write(last+64,0,serial);
    write(view-40,16,64u);
    saved.resize(1); tick(); CHECK(!b::changed);
    write(view-40,16,8u);
    last[64+20]=1; tick(); CHECK(!b::changed);
    last[64+20]=0; last[64+11]=1; tick(); CHECK(!b::changed);
    last[64+11]=0; tick(); CHECK(badge(4)==b::wanted && badge(0)==before);
    const b::Badge other{0x8CACCF14,0x41DD2EAF};
    write(row(4),32,other); saved.clear(); tick(); CHECK(badge(4)==other);
    // Multiple markers in the same position or a recycled generation cannot
    // qualify. A car icon in the same position must never get our modifier.
    mods[1]=b::kLucia; mods[2]=0;
    write(mapFixture,0x44,2u); write(pins+0x2a0,0xd0,pos);
    saved.resize(1); tick(); CHECK(added==1);
    slots[2]=0x80000000; slots[1]=0x09000000;
    tick(); CHECK(added==1);
    slots[1]=0x08000000; tick(); CHECK(added==2);
    CHECK(mods[1]==b::kModifier && !mods[2] && b::owned[0].restore==b::kLucia);
    b::clear();
    CHECK(removed==2 && !b::ownCount && !b::changed && mods[1]==b::kLucia);
    // Legacy marker format with the SFB 1000 modifier order.
    mods[1]=b::kJason; mods[2]=b::kModifier; write(mapFixture,0x44,3u);
    SetEnvironmentVariableA(b::pinCache,"00000108 00000368 ");
    b::loadPins(); tick();
    CHECK(added==2 && b::owned[0].added && b::owned[0].restore==b::kJason);
    CHECK(mods[1]==b::kModifier && !mods[2]);
    // The game may refresh its own letter while a bag is still present.
    mods[2]=b::kLucia; write(mapFixture,0x44,3u); tick();
    CHECK(mods[1]==b::kModifier && !mods[2] && b::owned[0].restore==b::kLucia);
    denyModifier=b::kLucia; saved.clear(); tick();
    CHECK(at32(mapFixture,0x44)==1 && b::ownCount==1);
    denyModifier=0; tick();
    CHECK(mods[1]==b::kLucia && !b::ownCount);
    denyModifier=b::kModifier; saved.resize(1); tick();
    CHECK(mods[1]==b::kLucia && !b::ownCount);
    denyModifier=0; tick();
    CHECK(b::ownCount==1 && mods[1]==b::kModifier);
    write(mapFixture,0xc8,999u); mods[1]=b::kJason;
    saved.clear(); tick();
    CHECK(!b::ownCount && mods[1]==b::kJason && !mods[2]);
    // A native can return false despite dispatching the change. Track
    // a new driver even when the letter was never visibly reinserted.
    deferredRemoval=true;
    saved.resize(1); tick();
    CHECK(b::owned[0].restore==b::kJason && mods[1]==b::kModifier && !mods[2]);
    apply(mapFixture,b::kLucia); CHECK(forwarded==8);
    saved.clear(); tick(); tick();
    CHECK(!b::ownCount && mods[1]==b::kLucia && !mods[2]);
    apply(mapFixture,b::kLucia); CHECK(forwarded==9);
    deferredRemoval=false;
    b::rider::active=false;
    saved.resize(1); tick();
    CHECK(mods[1]==b::kLucia && !b::ownCount);
    saved.clear(); tick();
    std::puts("Minimap: only bag while loaded, J/L restored when empty, legacy marker migration, failed calls and recycled token OK.");
    // The title skips placeholder vehicles in the input, but includes
    // separator rows in the displayed list. Keep the adjacent car's bag.
    b::mapReady=false;
    write(first-56,0,2u); write(first-32,0,2u);
    write(first,0,UINT32_MAX); write(first+64,0,serial); write(first+64,24,sfb);
    first[64+8]=1;
    write(last+64,0,serial+90);
    write(row(2),24,0x682549AAu); write(row(2),32,b::wanted);
    constexpr b::Badge jason{0xD1F6831A,0x41DD2EAF},lucia{0x8F027D27,0x41DD2EAF};
    write(row(0),32,jason);
    tick(); CHECK(badge(0)==jason && !b::changed);
    saved.resize(1); tick();
    CHECK(badge(0)==b::wanted && b::changed==1 && badge(2)==b::wanted && badge(4)==other);
    // The open app can rebuild the row while a motorcycle is loaded.
    write(row(0),32,lucia); tick(); CHECK(badge(0)==b::wanted);
    saved.clear(); tick();
    CHECK(badge(0)==lucia && badge(2)==b::wanted && !b::changed);
    saved.resize(1); tick(); CHECK(badge(0)==b::wanted);
    saved.clear(); tick(); CHECK(badge(0)==lucia);
    constexpr b::Badge custom{0x1234,0x5678};
    write(row(0),32,custom);
    saved.resize(1); tick(); CHECK(badge(0)==custom && !b::changed);
    write(row(0),32,jason); tick(); CHECK(badge(0)==b::wanted);
    saved.clear(); tick(); CHECK(badge(0)==jason && badge(2)==b::wanted);
    std::puts("Scooter Bros: empty J/L, loaded bag, list rebuilt, placeholder skipped, native car and custom icons preserved.");
    // A real physical bag is enough to resolve the badge with the journal still pending.
    saved.clear();
    linked=true; loadBag(30,0);
    CHECK(racks::tick(me));
    CHECK(b::collect(fakeTime) && b::carrying({serial,sfb}));
    linked=false;
    CHECK(!b::collect(fakeTime) && !b::carrying({serial,sfb}));
    racks::clearAll();
    mapFixture=nullptr;
    b::mapReady=false; b::notify=nullptr;
    write(image,b::kBlips,U{}); write(image,0xABCE178,U{}); write(image,0xABCE1B0,U{});
    std::puts("Scooter Bros and map: both slots, identical bikes, service rows, reload, stale markers and last withdrawal OK.");
}
template<class T> T proc(HMODULE dll,const char* name) {
    const auto address=GetProcAddress(dll,name);
    CHECK(address);
    T entry{};
    std::memcpy(&entry,&address,sizeof entry);
    return entry;
}
HMODULE loadTestModule(const wchar_t* file) {
    wchar_t fullPath[2048]{};
    const auto nChars=GetFullPathNameW(file,2048,fullPath,nullptr);
    CHECK(nChars && nChars<2048);
    const auto h=LoadLibraryW(fullPath);
    if(!h) std::printf("Load failure %lu: %ls\n",GetLastError(),fullPath);
    CHECK(h);
    return h;
}
void reservationTests() {
    CHECK(!GetModuleHandleW(L"AutoStash.asi"));
    const auto current=loadTestModule(L"build\\test\\AutoStash.asi");
    CHECK(current && GetModuleHandleW(L"AutoStash.asi")==current);
    auto allow=proc<int(*)(BOOL)>(current,"setReservation");
    pairOfBags();
    packing::initialize();
    packFor(4400);
    CHECK(!pack.calls && allow(TRUE)>0);
    pack.delay=4000;
    packFor(2200);
    CHECK(pack.pending && pack.calls==1);
    const int claims=allow(TRUE);
    releaseTarget(); onBike=true;
    packFor(5200);
    CHECK(allow(FALSE)>claims && pack.calls==1 && pack.verified==1);
    CHECK(amount(30,jewelry)==4 && !packing::state.stopped);
    CHECK(FreeLibrary(current) && !GetModuleHandleW(L"AutoStash.asi"));

    const auto legacy=loadTestModule(L"build\\legacy\\AutoStash.asi");
    CHECK(legacy && !GetProcAddress(legacy,"AutoStashReserveBikeV1"));
    pairOfBags();
    packing::initialize();
    releaseTarget(); onBike=true;
    packFor(8000);
    CHECK(!pack.calls);
    onBike=false;
    CHECK(give(bike));
    packFor(5000);
    CHECK(!pack.calls);
    packFor(5200);
    CHECK(pack.calls==1 && pack.verified==1 && amount(30,jewelry)==4);
    CHECK(FreeLibrary(legacy) && !GetModuleHandleW(L"AutoStash.asi"));
    std::puts("AutoStash test doubles: refused reservation, delayed move while mounting and legacy handoff OK.");
}
void settingsTests() {
    wchar_t file[MAX_PATH]{};
    const auto len=GetFullPathNameW(L"build",MAX_PATH,file,nullptr);
    CHECK(len && len<MAX_PATH);
    auto read=[&](const std::string& values) {
        wchar_t name[MAX_PATH]{};
        CHECK(GetTempFileNameW(file,L"sgi",0,name));
        { std::ofstream out(name); out<<"[SaddleGear]\n"<<values<<"\n"; CHECK(out.good()); }
        auto cfg=Settings::read(name);
        CHECK(DeleteFileW(name));
        return cfg;
    };
    const auto defaults=read("Language=de");
    CHECK(defaults.stashSize==2 && defaults.packDelayMs==1500 && !defaults.invalid &&
          defaults.autoPack && defaults.removeEmptyBags && defaults.showBags && defaults.itemsWheel &&
          defaults.keepParked && defaults.showBagIcons && defaults.showStashValue);
    const auto off=read("AutoPack=0\nRemoveEmptyBags=0\nShowBags=0\nItemsWheel=0\nKeepParked=0\n"
                        "ShowBagIcons=0\nShowStashValue=0\nPackDelayMs=10000");
    CHECK(!off.invalid && off.packDelayMs==10000 && !off.autoPack && !off.removeEmptyBags &&
          !off.showBags && !off.itemsWheel && !off.showBagIcons && !off.showStashValue && !off.keepParked);
    for(const auto* raw:{"-2","0","1","3","5","7","9","11","12","10oops","4.0","99999999999999999999999999999999999"}) {
        const auto bad=read(std::string("StashSize=")+raw+"\nAutoPack=0\nPackDelayMs=499\nShowBags=2");
        CHECK(bad.invalid && bad.stashSize==2 && bad.packDelayMs==1500 && bad.showBags && !bad.autoPack);
    }
    const auto bad=read("StashSize=4\nPackDelayMs=10001\nItemsWheel=-1");
    CHECK(bad.invalid && bad.stashSize==4 && bad.packDelayMs==1500 && bad.itemsWheel);
    const I classes[]={0x5A35C197,0xEFFB6D24,0xA53B57A1,0x141D3563,0xF8C87D86};
    const auto key=textOf(id(5));
    std::string ten;
    for(I size=2;size<=10;size+=2) {
        settings=read("StashSize="+std::to_string(size)+"\nPackDelayMs=500");
        reset();
        CHECK(!settings.invalid && settings.stashSize==size && settings.packDelayMs==500);
        CHECK(at32(model,kStorageClass)==classes[size/2-1] && !activePlace(0));
        CHECK(!activePlace(0xFFFFFFFE) && (size==10 || !activePlace(kPlaces[size])));
        for(I i=0;i<size;++i) {
            CHECK(activePlace(kPlaces[i]) && placeIndex(kPlaces[i])==i && !full(bike));
            make(cargo,30+10*i,21,realBag,kPlaces[i]);
            make(cargo,31+10*i,30+10*i,jewelry,kLootSlot,i+1);
        }
        CHECK(full(bike));
        const auto& trunk=inv.at({cargo,21});
        std::vector<BagNote> bags;
        CHECK(bagsIn(cargo,trunk,bags) && bags.size()==size);
        const Notes expected{{key,bags}};
        Notes parsed;
        CHECK(notesOf(lineOf(expected),parsed) && parsed==expected);
        racks::Slots visibleBags{};
        CHECK(racks::slots(bike,visibleBags) && visibleBags[0]==id(30) && visibleBags[1]==id(40));
        CHECK(racks::tick(me) && racks::tick(me) && !racks::tick(me) && props.size()==2);
        if(size==10) {
            ten=lineOf(expected);
            auto dup=expected;
            dup.at(key)[8].slot=dup.at(key)[6].slot;
            CHECK(!notesOf(lineOf(dup),parsed));
            auto& last=inv.at({cargo,120});
            last.slot=kPlaces[5];
            CHECK(!bagsIn(cargo,trunk,bags) && !racks::slots(bike,visibleBags));
            last.slot=kPlaces[9];
            last.guid=id(80);
            CHECK(!bagsIn(cargo,trunk,bags) && !racks::slots(bike,visibleBags));
            last.guid=id(120);
            for(I i=0;i<9;++i) retire(cargo,30+10*i);
            CHECK(racks::slots(bike,visibleBags) && visibleBags[0]==id(120) && !visibleBags[1].valid());
        }
    }

    // A lower setting cannot turn a ten-bag save into a partial or empty save.
    settings={};
    reset();
    warnings=requests=0;
    capacityWarning=false;
    CHECK(notesOf(ten,g_notes) && lineOf(g_notes)==ten);
    ownBike(bike,id(5));
    minding<simulateAdd>(true);
    rememberBags(key,{});
    CHECK(!fitsSavedBags(key) && fitsSavedBags(textOf(id(6))) && lineOf(g_notes)==ten);
    CHECK(!requests && !g_ownNow->ready && warnings==1 && inv.at({cargo,21}).children==0);
    settings.stashSize=10;
    reset();
    CHECK(notesOf(ten,g_notes) && fitsSavedBags(key));
    ownBike(bike,id(5));
    minding<simulateAdd>(true);
    CHECK(g_ownNow->ready && !g_ownNow->refused && full(bike) && g_notes.at(key).size()==10);
    for(const auto& b:g_notes.at(key))
        CHECK(b.loot.size()==1 && b.loot.front().quantity==int64_t(placeIndex(b.slot)+1));
    CHECK(requests==20);
    std::puts("INI: valid, missing and malformed values, 2/4/6/8/10 limits, sparse props, protected shrink and ten-bag restore OK.");

    settings=off;
    pairOfBags();
    CHECK(!racks::tick(me) && props.empty() && racks::records[0].bike==bike);
    packFor(13000);
    CHECK(!pack.calls && !pack.releases && full(bike));
    settings={};
    settings.stashSize=10;
    settings.autoPack=false;
    pairOfBags();
    make(cargo,50,21,realBag,kPlaces[9]);
    packFor(6000);
    CHECK(!pack.calls && pack.clean==1 && pack.released==50 && amount(30,jewelry)==2 && amount(40,jewelry)==2);
    settings.autoPack=true;
    settings.removeEmptyBags=false;
    settings.packDelayMs=4000;
    pairOfBags();
    pack.keepEmpty=true;
    packFor(4000);
    CHECK(!pack.calls);
    packFor(8000);
    CHECK(pack.verified==1 && !pack.releases && amount(30,jewelry)==4 && inv.at({cargo,21}).children==2);
    settings.removeEmptyBags=true;
    settings.packDelayMs=500;
    pairOfBags(jewelry,1,1);
    for(I i=2;i<10;++i) {
        make(cargo,30+10*i,21,realBag,kPlaces[i]);
        make(cargo,31+10*i,30+10*i,jewelry,kLootSlot,1);
    }
    CHECK(full(bike));
    linked=true;
    unlink(bike);
    minding(true);
    packFor(18000);
    CHECK(pack.calls==9 && pack.verified==9 && amount(30,jewelry)==10 && !full(bike));
    CHECK(!packing::state.stopped && g_notes.at(key).size()==1 && g_notes.at(key)[0].loot[0].quantity==10);
    settings={};
    reset();
    std::puts("Settings: hidden props, packing and cleanup switches, packing delay and ten-bag consolidation OK.");
}
void languageTests() {
    saddle::msg::Pack packText;
    l10n::Selection cfg;
    const auto en=packText.select(cfg,0);
    CHECK(!packText.accepted && std::strstr(en(saddle::msg::Packing),"unconfirmed"));
    const auto de=packText.select(cfg,l10n::languageId("de-de"));
    CHECK(!packText.accepted && std::strstr(de(saddle::msg::BagFile),"Taschendatei"));
    cfg.folder=L"locales\\";
    cfg.code="fr";
    const auto fr=packText.select(cfg,l10n::languageId("de"));
    CHECK(packText.accepted==5 && std::strstr(fr(saddle::msg::BagFile),"Fichier"));
    CHECK(l10n::normalize(L"../bad")=="en" && l10n::normalize(L"Auto").empty());
    std::puts("Languages: built-in EN/DE, French file override and language selection OK.");
}
// Optional integration run with an external ASI and an explicit test host.
U* autoNative(U hash,const U* cells,int argc) {
    std::memset(ret,0,sizeof ret);
    switch(hash) {
    case 0x582C0998B0981713: return answer(fakeTime);
    case 0x124601077D955A79: return answer(onBike);
    case 0xE7A37576779202C1:
        CHECK(argc==5 && cells[0]==player);
        *reinterpret_cast<Guid*>(cells[4])=id(2);
        return answer(true);
    case 0x1CBF7518D855D957:
        CHECK(argc==3 && cells[0]==cargo);
        if(cells[1]) return ret;
        *reinterpret_cast<Guid*>(cells[2])=id(20);
        return answer(true);
    }
    init(hash);
    for(int i=0;i<argc;++i) put(cells[i]);
    pack.other=true;
    auto* out=call();
    pack.other=false;
    return out;
}
void paired(const wchar_t* path,const wchar_t* hostPath) {
    const auto host=loadTestModule(hostPath);
    using Setup=void(*)(U*(*)(U,const U*,int),void(*)(const char*,bool),unsigned,U);
    auto setup=proc<Setup>(host,"setMock");
    auto tick=proc<DWORD(*)()>(host,"advanceFiber");
    auto stopped=proc<bool(*)()>(host,"stopped");
    for(int scenario=0;scenario<3;++scenario) {
        pairOfBags();
        make(player,2,1,0x4F31C2D3,0xD07C7F8D);
        const auto prev=warnings;
        setup(autoNative,[](const char* line,bool warn) {
            if(warn) ++warnings;
            if(std::strstr(line,"AutoStash: verified")) ++pack.verified;
        },kGameBuild,0);
        const auto mod=loadTestModule(path);
        CHECK(mod && GetModuleHandleW(L"AutoStash.asi")==mod);
        const bool compatible=GetProcAddress(mod,"AutoStashReserveBikeV1")!=nullptr;
        pack.keepEmpty=true;
        if(scenario==1) { releaseTarget(); onBike=true; }
        if(scenario==2) pack.delay=4000;
        auto due=fakeTime;
        for(int i=0;i<700;++i) {
            fakeTime+=20;
            commitMove();
            if(scenario==2 && pack.pending && (compatible || fakeTime>=pack.due-300)) {
                releaseTarget(); onBike=true;
            }
            if(fakeTime>=due) {
                const auto wait=tick();
                CHECK(wait!=INFINITE);
                due=fakeTime+wait;
            }
            packing::tick<simulateRemoval>(lead,me,fakeTime);
        }
        CHECK(pack.calls==1 && pack.verified==1 && amount(30,jewelry)==4 && warnings==prev);
        CHECK(pack.otherCalls==int(!compatible && scenario==1) && !packing::state.stopped);
        if(!compatible && onBike) {
            onBike=false;
            CHECK(give(bike));
            packFor(11000);
        }
        CHECK(pack.releases==1 && pack.clean==1 && !full(bike));
        CHECK(FreeLibrary(mod) && stopped());
        std::printf("AutoStash %s + SaddleGear: %s, exactly one verified transfer, 4 units conserved.\n",
            compatible?"with reservation":"legacy",scenario==0?"parked":scenario==1?"riding":"mount during delayed commit");
    }
    CHECK(FreeLibrary(host));
}
void run(const wchar_t* autoStash,const wchar_t* hostPath) {
    vh::init=init; vh::push=put; vh::call=call; vh::wait=wait; vh::log=log; vh::spawn=spawn;
    vh::build=[]()->I{return kGameBuild;};
    vh::available=[](U hash)->BOOL{return hash!=packing::kSlotCount || !pack.missingCount;};
    image=static_cast<uint8_t*>(VirtualAlloc(nullptr,kImageSize,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE));
    CHECK(image!=nullptr);
    g_base=reinterpret_cast<uintptr_t>(image);
    g_entity=record; g_tags=tag; g_tagIndex=index;
    write(car,0x20,model+0); car[0x30]=2;
    write(image,kTagRegistryRva,registry+0); write(registry,0x10,list+0);
    geometry();
    sportFit();
    interactions();
    loadout();
    registeredStow();
    mapValueTests();
    markerTests();
    inventory();
    journal();
    visuals();
    autoPack();
    emptyBags();
    languageTests();
    if(autoStash) paired(autoStash,hostPath);
    else reservationTests();
    settingsTests();
    VirtualFree(image,0,MEM_RELEASE);
}
}
int wmain(int argc,wchar_t** argv) {
    if(argc!=1 && argc!=3) return 2;
    test::run(argc==3 ? argv[1] : nullptr,argc==3 ? argv[2] : nullptr);
    std::printf("PASS: %d assertions, including inventory calls and ABI layout.\n",checks);
}
