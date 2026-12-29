// SaddleGear. Adapted from matstar862/BikeStash 0.14.0 (MIT).
// The bike tag and the open-bed bits enable the original localized prompts.
// A standalone vehicle inventory holds real bags. Keep the vehicle's registered
// number intact and leave the game's last-ridden-vehicle records alone.
#include "fit.hpp"
#include "limits.hpp"
#include "../vendor/minhook/include/MinHook.h"
#include "../build/locale_data.hpp"
#include <charconv>
namespace {
saddle::msg::Pack messages;
saddle::msg::Text tr;
l10n::Selection language;
constexpr char kVersion[]="1.0";
#include "settings.hpp"
constexpr uint32_t kGameBuild = 0x6AF783D4; // 1.0.2.1

// Game functions, only used when their first bytes are the ones of this build.
constexpr uint64_t kEntityRva = 0x007BA630, kTagsRva = 0x04DB6340, kTagIndexRva = 0x032EBD00, kTagRegistryRva = 0x08566280;
constexpr uint8_t kEntityStart[] = {0x56, 0x48, 0x83, 0xEC, 0x20, 0xE8, 0x96, 0xCC, 0xC7, 0xFF, 0x48, 0x85, 0xC0, 0x74, 0x1E, 0x48};
constexpr uint8_t kTagsStart[] = {0x89, 0xC8, 0x25, 0x00, 0x00, 0x3E, 0x00, 0x3D, 0x00, 0x00, 0x04, 0x00};
constexpr uint8_t kTagIndexStart[] = {0xB8, 0xFF, 0xFF, 0xFF, 0xFF, 0x85, 0xC9, 0x74, 0x19, 0x41, 0x89, 0xCA};
// The game's table of vehicles and the handle of one in it, as ViceHook's worldGetAll reads them (first seen in VISE, both MIT).
constexpr uint64_t kVehiclesRva = 0x0ABBE8C8, kHandleRva = 0x002A6520;
constexpr uint8_t kHandleStart[] = {0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x38, 0xC5, 0xF8, 0x57, 0xC0, 0x48, 0x89, 0xD6, 0x48, 0x89, 0xCF};
struct VehicleTable {
    uint8_t* storage;
    uint32_t stride, capacity, used, reserved;
    uint64_t pages, freeHead;
    const uint32_t* slots;
    uint32_t mask, pad;
};
using HandleFn = void(const uint8_t* entity, void* handle16, int mode); // mode 0: only looks it up
HandleFn* g_handle = nullptr;
using EntityFn = uint8_t*(const void* handle16);
using TagsFn = uint8_t*(uint32_t component);
using TagIndexFn = uint64_t(uint32_t, uint64_t, uint32_t, uint32_t);
EntityFn* g_entity = nullptr;
TagsFn* g_tags = nullptr;
TagIndexFn* g_tagIndex = nullptr;
uintptr_t g_base = 0;

// Only borrow the game's hide / disable bits for the lid action while
// a bike is targeted. The same action is used on ordinary trunks.
constexpr uint64_t kLockRva=0x00004B40,kUnlockRva=0x04D9DAB0,kLockObjectRva=0x0AAD44E0;
constexpr uint8_t kUnlockStart[]={0x48,0x8B,0x01,0xFF,0x49,0x10,0x75};
constexpr uintptr_t kHideRva=0x5E53E10,kDisableRva=0x20F4AE0;
constexpr uint8_t kHideStart[]={0x48,0x83,0xEC,0x28,0xE8,0x17,0x0E,0xB9,0xFA,0x48,0x85,0xC0,0x74,0x07,0x80,0x88,0x8C,0,0,0,4};
constexpr uint8_t kDisableStart[]={0x48,0x83,0xEC,0x28,0xE8,0x47,0x01,0x8F,0xFE,0x48,0x85,0xC0,0x74,0x07,0x80,0x88,0x8C,0,0,0,2};
using LockFn=void(*)(void*);
LockFn lockGame{},unlockGame{};

constexpr uint32_t kNotForBoot = 0xD21F1E31; // the tag; its name isn't known
constexpr uint32_t kModelKey = 0x60, kMenuFlags = 0x41A, kTagBits = 0x680;
constexpr uint8_t kOpenLoadSpace = 2;
constexpr uint32_t kStorageClass = 0x138; // how many bags fit: read once, about a second after a vehicle appears. Bikes have none set, which gives 4

constexpr uint64_t kIsBike = 0xDEDA33888CCE42E0, kIsBicycle = 0xD7CA5AE9D45F5198;
constexpr uint64_t kFirstCarried = 0xB0D3D66927F932D5; // the bag on the back counts
constexpr uint64_t kNotMotorbikes[] = {
    0x3CBD42C50F146E14, 0x7F6580222551992E, 0x8EA8FC103C513F9A, // Eboost: electric, the game offers no storage on it
};

// Where the player has to stand, in metres from the middle of the bike. Kept a little longer than given, so that it doesn't flicker.
constexpr float kFrom = 0.7f, kTo = 2.4f, kSide = 0.9f;
constexpr float kOwnSide = 1.5f; // at an own bike the game shows LOADOUT from about 1.35 m to the side (measured): ours has to be there first
constexpr float kKeepFrom = 0.3f, kKeepTo = 3.0f, kKeepSide = 1.6f;
constexpr DWORD kEveryMs = 135;
constexpr DWORD kLookEveryMs = 500, kLookOnTheMoveMs = 2000, kAskAgainMs = 30000; // the game's whole list of vehicles is long: twice a second is enough, and less while driving

// Bags. Layout and calls as in BikeStash 0.8, tested there; the record layout is from Merge Da Bags (MIT, see NOTICES.txt).
constexpr uint64_t kInventoryFromVehicle = 0xE4281958371DFEEC, kRoot = 0x3A4F8A203A40DC55, kGetItem = 0x3B546F7668FF1710, kGetChild = 0xD4C7C4BB3265B7A0;
constexpr uint64_t kMakeInventory = 0x3BA6786D32DAC86E; // a motorbike that never held anything has no storage yet: the game makes it with this call at a car
constexpr uint64_t kItemOnEntity = 0x55B7A478431ADA8F, kTransfer = 0x7145869C1D7EF209, kStorageTask = 0x485347F7F7732E64, kDeleteCarriable = 0x50E65678F2F24D49;
constexpr uint32_t kTrunkSlot = 0x23C538BE, kFirstPlace = 0x4161789E;
constexpr uint32_t kButtonX = 0xE3BF959B; // INPUT_CONTEXT_X
constexpr uint32_t kStowBag = 0x4633C228, kOpenClose = 0x3491773F; // the prompts
constexpr float kMovingSpeed=4.f;
constexpr uint64_t kPromptsRva = 0x0A9B3E18; // the game's prompt list: active count +BF4, array +BF8, a prompt's number +24
constexpr DWORD kBagMovesMs = 900, kAnswerMs = 3000;

struct Guid {
    uint32_t w[4]{};
    bool valid() const { return w[0] | w[1] | w[2] | w[3]; }
    bool operator==(const Guid& o) const { return std::memcmp(w, o.w, sizeof w) == 0; }
};
struct alignas(16) Item {
    Guid guid;
    uint32_t item;
    uint32_t parent[4];
    uint32_t slot;
    uint32_t between[4];
    uint32_t children;
    uint8_t rest[256 - 0x3C];
};
static_assert(offsetof(Item, slot) == 0x24 && offsetof(Item, children) == 0x38);

struct Given { // what was changed, to put it back
    Vehicle bike{};
    uint8_t* info = nullptr;
    uint32_t tagWord = 0, tagBit = 0; // 0: the bike had the tag already
    uint64_t key{};
    bool flag = false;
} g_given;

struct Sized { uint8_t* info; uint32_t was; uint64_t model; }; // models whose size was set
Sized g_sized[32];
int g_sizedCount = 0;

void say(const char* text) {
    char line[200];
    std::snprintf(line, sizeof line, "[SaddleGear] %s", text);
    logLine(line);
}
bool saneGame(uintptr_t base) {
    if(!base) return false;
    __try {
        const auto* dos=reinterpret_cast<IMAGE_DOS_HEADER*>(base);
        if(dos->e_magic!=IMAGE_DOS_SIGNATURE || dos->e_lfanew<64 || dos->e_lfanew>4096) return false;
        const auto* nt=reinterpret_cast<IMAGE_NT_HEADERS64*>(base+dos->e_lfanew);
        return nt->Signature==IMAGE_NT_SIGNATURE && nt->FileHeader.TimeDateStamp==kGameBuild &&
            nt->FileHeader.Machine==IMAGE_FILE_MACHINE_AMD64 && nt->OptionalHeader.SizeOfImage==0x0B06D000;
    } __except(EXCEPTION_EXECUTE_HANDLER) { return false; }
}
bool matches(uintptr_t at, const uint8_t* bytes, size_t n) { return std::memcmp(reinterpret_cast<const void*>(at), bytes, n) == 0; }
uint64_t at64(const uint8_t* p, uint32_t offset) { return *reinterpret_cast<const volatile uint64_t*>(p + offset); }
uint32_t at32(const uint8_t* p, uint32_t offset) { return *reinterpret_cast<const volatile uint32_t*>(p + offset); }

bool resolve() {
    const auto base = reinterpret_cast<uintptr_t>(getGameBase());
    if (!saneGame(base)) return false;
    __try {
        const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
        if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0 || dos->e_lfanew > 0x1000) return false;
        const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
        if (nt->Signature != IMAGE_NT_SIGNATURE || nt->FileHeader.TimeDateStamp != kGameBuild) return false;
        if (!matches(base + kEntityRva, kEntityStart, sizeof kEntityStart) || !matches(base + kTagsRva, kTagsStart, sizeof kTagsStart)
            || !matches(base + kTagIndexRva, kTagIndexStart, sizeof kTagIndexStart)) return false;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    __try {
        constexpr uint8_t lockBytes[]={0x41,0x57,0x41,0x56,0x56,0x57,0x55,0x53,0x48,0x83,0xEC,0x28};
        if(!matches(base+kLockRva,lockBytes,sizeof lockBytes) && *reinterpret_cast<uint8_t*>(base+kLockRva)!=0xe9) return false;
        if(!matches(base+kUnlockRva,kUnlockStart,sizeof kUnlockStart) ||
            !matches(base+kHideRva,kHideStart,sizeof kHideStart) ||
            !matches(base+kDisableRva,kDisableStart,sizeof kDisableStart)) return false;
        lockGame=reinterpret_cast<LockFn>(base+kLockRva);
        unlockGame=reinterpret_cast<LockFn>(base+kUnlockRva);
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    __try {
        if (matches(base + kHandleRva, kHandleStart, sizeof kHandleStart)) g_handle = reinterpret_cast<HandleFn*>(base + kHandleRva);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_handle = nullptr;
    }
    g_base = base;
    g_entity = reinterpret_cast<EntityFn*>(base + kEntityRva);
    g_tags = reinterpret_cast<TagsFn*>(base + kTagsRva);
    g_tagIndex = reinterpret_cast<TagIndexFn*>(base + kTagIndexRva);
    return true;
}

// The game's own record of a vehicle, or null when it is gone. Only inside __try.
uint8_t* recordOf(const Vehicle& v) {
    alignas(16) uint8_t handle[16];
    std::memcpy(handle, &v, sizeof handle);
    uint8_t* e = g_entity(handle);
    return e && e[0x30] == 2 ? e : nullptr; // 2: a vehicle
}

uint8_t* infoOf(uint8_t* e) { return reinterpret_cast<uint8_t*>(at64(e, 0x20)); }

uint32_t* tagWords(uint8_t* e) {
    uint8_t* own = g_tags(at32(e, 0x9C));
    return own ? reinterpret_cast<uint32_t*>(own + kTagBits) : nullptr;
}

// The place of the tag in every vehicle's tags, or -1.
int tagPlace() {
    const auto* registry = reinterpret_cast<const uint8_t*>(at64(reinterpret_cast<const uint8_t*>(g_base), static_cast<uint32_t>(kTagRegistryRva)));
    const auto* list = registry ? reinterpret_cast<const uint8_t*>(at64(registry, 0x10)) : nullptr;
    if (!list) return -1;
    const auto i = static_cast<uint32_t>(g_tagIndex(at32(list, 0x14), at64(list, 0x18), at32(registry, 0x3C), kNotForBoot));
    return i <= 4096 ? static_cast<int>(i) : -1;
}

const uint8_t* promptList() { return reinterpret_cast<const uint8_t*>(at64(reinterpret_cast<const uint8_t*>(g_base), static_cast<uint32_t>(kPromptsRva))); }

struct LidOption {
    uint8_t* option{};
    uint8_t changed{};
    bool retained{};
};
LidOption lidOptions[8]{};
size_t lidCount{};
// Read the complete list under the HUD lock, including hidden options.
// Check membership and action ID again before restoring any borrowed bit.
void syncLid(bool hide) {
    if((!hide && !lidCount) || !lockGame) return;
    auto* lock=reinterpret_cast<void*>(g_base+kLockObjectRva);
    __try {
        lockGame(lock);
        __try {
            const auto* list=promptList();
            const auto count=list ? at32(list,0xAC):0;
            if(count>200) return;
            for(size_t j=0;j<lidCount;++j) lidOptions[j].retained=false;
            for(uint32_t i=0;i<count;++i) {
                auto* ptr=reinterpret_cast<uint8_t*>(at64(list,0xB0+i*8));
                if(!ptr || at32(ptr,0x24)!=kOpenClose) continue;
                size_t j=0;
                while(j<lidCount && lidOptions[j].option!=ptr) ++j;
                if(j==lidCount) {
                    if(!hide || j==std::size(lidOptions)) continue;
                    lidOptions[lidCount++]={ptr};
                }
                auto& item=lidOptions[j];
                item.retained=true;
                auto& flags=ptr[0x8C];
                if(hide) {
                    constexpr uint8_t mask=6; // VI_HIDE_INTERACT_OPTION | VI_DISABLE_INTERACT_OPTION
                    item.changed|=static_cast<uint8_t>(mask & ~flags);
                    flags|=mask;
                } else flags&=static_cast<uint8_t>(~item.changed);
            }
            size_t kept=0;
            if(hide) for(size_t j=0;j<lidCount;++j)
                if(lidOptions[j].retained) lidOptions[kept++]=lidOptions[j];
            lidCount=kept;
        } __finally { unlockGame(lock); }
    } __except(EXCEPTION_EXECUTE_HANDLER) { lidCount=0; }
}

// On a hot reload a legacy build can leave its A prompt registered. Only retire
// that saved handle. This build never registers a wardrobe prompt.
void retireLegacyPrompt() {
    constexpr char pending[]="SADDLEGEAR_WARDROBE";
    char text[32]{};
    const auto n=GetEnvironmentVariableA(pending,text,sizeof text);
    if(!n || n>=sizeof text) return;
    int handle{};
    auto end=std::from_chars(text,text+n,handle);
    if(end.ec==std::errc{} && end.ptr==text+n && handle>0 &&
       vh::invoke<bool>(0x22EA7656CB8B9604,handle))
        vh::invoke<void>(0xB2EC30A6FF121772,handle);
    SetEnvironmentVariableA(pending,nullptr);
}

void linkBack();
void lendBack() {
    syncLid(false);
    if (!g_given.info) return;
    const Given was = g_given;
    g_given = {};
    __try {
        if(at64(was.info,kModelKey)!=was.key) return;
        if (was.flag) was.info[kMenuFlags] &= static_cast<uint8_t>(~kOpenLoadSpace);
        uint8_t* e = recordOf(was.bike);
        if (!e || infoOf(e) != was.info) return;
        if (was.tagBit)
            if (uint32_t* words = tagWords(e)) words[was.tagWord] &= ~was.tagBit;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        say("putting a bike's values back failed");
    }
}

bool same(const Vehicle& a, const Vehicle& b) { return std::memcmp(&a, &b, sizeof a) == 0; }

bool give(const Vehicle& bike) {
    __try {
        uint8_t* e = recordOf(bike);
        uint8_t* info = e ? infoOf(e) : nullptr;
        uint32_t* words = e ? tagWords(e) : nullptr;
        const int place = tagPlace();
        if (!info || !words || place < 0 || at32(info,kStorageClass)!=settings.storageClass()) return false;
        const uint32_t word = static_cast<uint32_t>(place) >> 5, bit = 1u << (place & 31);
        g_given.bike = bike;
        g_given.key=at64(info,kModelKey);
        g_given.flag = !(info[kMenuFlags] & kOpenLoadSpace);
        g_given.tagWord = word;
        g_given.tagBit = words[word] & bit ? 0 : bit;
        g_given.info = info;
        info[kMenuFlags] |= kOpenLoadSpace;
        words[word] |= bit;
        syncLid(true);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

uint64_t modelOf(const Vehicle& v) {
    __try {
        uint8_t* e = recordOf(v);
        uint8_t* info = e ? infoOf(e) : nullptr;
        return info ? at64(info, kModelKey) : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

bool isMotorbike(uint64_t model) { // 64 bits here; the SDK's own wrappers take 32
    // The game is asked once per model: there can be hundreds of vehicles around, and every question takes time. A "no" is asked again after a while.
    struct Kind { bool bike; DWORD asked; };
    static std::unordered_map<uint64_t, Kind> kinds;
    if (!model || std::find(std::begin(kNotMotorbikes), std::end(kNotMotorbikes), model) != std::end(kNotMotorbikes)) return false;
    const DWORD now = GetTickCount();
    const auto known = kinds.find(model);
    if (known != kinds.end() && (known->second.bike || now - known->second.asked < kAskAgainMs)) return known->second.bike;
    const bool bike = fit::profile(model).key || (vh::invoke<bool>(kIsBike,model) && !vh::invoke<bool>(kIsBicycle,model));
    kinds[model] = {bike, now};
    return bike;
}

bool isMotorbike(const Vehicle& v) { return isMotorbike(modelOf(v)); }

struct Place { float back, side; };

Place placeAt(const Vehicle& bike, const Vector3& me) {
    const Vector3 c = ENTITY::GET_ENTITY_COORDS(bike, TRUE);
    const float h = ENTITY::GET_ENTITY_HEADING(bike), dx = me.x - c.x, dy = me.y - c.y;
    if (std::fabs(me.z - c.z) > 1.8f) return {-99.0f, 0.0f};
    return {dx * std::sin(h) - dy * std::cos(h), dx * std::cos(h) + dy * std::sin(h)};
}

// Gives the model of every motorbike around its size, before the game makes the storage of the first one.
void sizeOf(uint8_t* info) {
    __try {
        const auto key=at64(info,kModelKey);
        if(!key) return;
        for(int i=0;i<g_sizedCount;++i) if(g_sized[i].info==info) {
            if(g_sized[i].model==key) {
                if(!at32(info,kStorageClass)) *reinterpret_cast<volatile uint32_t*>(info+kStorageClass)=settings.storageClass();
                return;
            }
            g_sized[i]=g_sized[--g_sizedCount];
            break;
        }
        if(g_sizedCount==static_cast<int>(std::size(g_sized))) return;
        const uint32_t was = at32(info, kStorageClass);
        if (was != 0 && was != settings.storageClass()) return; // the game or another mod gave it a size
        g_sized[g_sizedCount++] = {info, was, key};
        *reinterpret_cast<volatile uint32_t*>(info + kStorageClass) = settings.storageClass();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

void keepSizes() { // every frame: the game can fill in its own data again while it loads
    int again = 0;
    for (int i=g_sizedCount-1; i>=0; --i) {
        __try {
            if(at64(g_sized[i].info,kModelKey)!=g_sized[i].model) {
                g_sized[i]=g_sized[--g_sizedCount];
            } else if (at32(g_sized[i].info, kStorageClass) == 0) {
                *reinterpret_cast<volatile uint32_t*>(g_sized[i].info + kStorageClass) = settings.storageClass();
                ++again;
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            g_sized[i]=g_sized[--g_sizedCount];
        }
    }
    if (again) say("the game had taken the size of bikes away: set again");
}

// The motorbikes in the world. The game's whole list is read now and then; in between only these few are looked at.
Entity g_bikes[128];
int g_bikeCount = 0;

void sizeOfVehicle(const Vehicle& v) {
    uint8_t* info = nullptr;
    __try {
        uint8_t* e = recordOf(v);
        info = e ? infoOf(e) : nullptr;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
    if (info) sizeOf(info);
}

// Only reads: the model of each vehicle in the game's table, and the handle of the motorbikes. ViceHook's own list copies the whole table first, which takes far longer.
int bikesInTable(Entity* out, int most) { // -1: the table isn't as expected
    if (!g_handle) return -1;
    __try {
        const auto* t = reinterpret_cast<const VehicleTable*>(at64(reinterpret_cast<const uint8_t*>(g_base), static_cast<uint32_t>(kVehiclesRva)));
        if (!t || !t->storage || !t->slots || !t->mask || t->stride < 0x40 || t->stride > 0x4000 || !t->capacity || t->capacity > 65536 || t->used > t->capacity) return -1;
        int n = 0;
        for (uint32_t i = 0; i < t->capacity && n < most; ++i) {
            if ((t->slots[i] & t->mask) != t->mask) continue; // a free place
            uint8_t* e = t->storage + static_cast<size_t>(i) * t->stride;
            const uint8_t* info = infoOf(e);
            if (!info || !isMotorbike(at64(info, kModelKey))) continue;
            alignas(16) uint64_t h[2] = {};
            g_handle(e, h, 0);
            Entity v{};
            std::memcpy(&v, h, sizeof h);
            if (v.valid() && recordOf(v) == e) out[n++] = v; // the handle must lead back to it
        }
        return n;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}


// Fallback for ViceHook versions without worldGetAll. Copy the managed array
// before calling another native, then include the vehicle currently being ridden.
int bikesInList(Entity* out,int most) {
    alignas(16) uint64_t data[8]{};
    const Ped p=PLAYER::PLAYER_PED_ID();
    vh::invoke<void>(0x05DEF27D30079634,p,data);
    Entity nearbyVehicles[512]{};
    uint64_t count=0;
    __try {
        if(data[0]>65535 && !(data[0]&7)) {
            std::memcpy(&count,reinterpret_cast<void*>(data[0]+16),8);
            if(count<=std::size(nearbyVehicles)) std::memcpy(nearbyVehicles,reinterpret_cast<void*>(data[0]+40),count*sizeof(Entity));
            else count=0;
        }
    } __except(EXCEPTION_EXECUTE_HANDLER) { count=0; }
    int n=0;
    const auto current=PED::GET_VEHICLE_PED_IS_USING(p,FALSE);
    if(current.valid() && isMotorbike(current)) out[n++]=current;
    for(uint64_t i=0;i<count && n<most;++i)
        if(nearbyVehicles[i]!=current && isMotorbike(nearbyVehicles[i])) out[n++]=nearbyVehicles[i];
    return n;
}
void lookForBikes(DWORD every) {
    static DWORD last = 0;
    if (last && GetTickCount() - last < every) {
        g_bikeCount = static_cast<int>(std::remove_if(g_bikes, g_bikes + g_bikeCount, [](const Entity& v) { return modelOf(v) == 0; }) - g_bikes); // gone since
        return;
    }
    last = GetTickCount();
    static bool told = false;
    g_bikeCount = bikesInTable(g_bikes, static_cast<int>(std::size(g_bikes)));
    if (g_bikeCount < 0) {
        if (!told) say("Using the nearby vehicle list.");
        told = true;
        g_bikeCount = bikesInList(g_bikes, static_cast<int>(std::size(g_bikes)));
    }
    for (int i = 0; i < g_bikeCount; ++i) sizeOfVehicle(g_bikes[i]);
}

void sizesBack() {
    while (g_sizedCount > 0) {
        const Sized m = g_sized[--g_sizedCount];
        __try {
            if (at64(m.info,kModelKey)==m.model && at32(m.info, kStorageClass) == settings.storageClass()) *reinterpret_cast<volatile uint32_t*>(m.info + kStorageClass) = m.was;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
    }
}

// The nearest motorbike the player stands behind. From the game's own list: GET_CLOSEST_VEHICLE can give a car beside it.
bool isOwn(const Vehicle& bike);

bool findBike(const Vector3& me, const Entity* all, int n, Vehicle& found) {
    float least = 99.0f;
    for (int i = 0; i < n; ++i) {
        const Vector3 c = ENTITY::GET_ENTITY_COORDS(all[i], TRUE);
        const float dx = c.x - me.x, dy = c.y - me.y, d = dx * dx + dy * dy;
        if (d > 8.0f || d >= least) continue;
        const Place p = placeAt(all[i], me);
        if (!(ENTITY::GET_ENTITY_SPEED(all[i])<.6f) || VEHICLE::GET_PED_IN_VEHICLE_SEAT(all[i],-1).valid() || vh::invoke<bool>(0x18AFB44582A4E077,all[i])) continue;
        if (!(p.back>=kFrom && p.back<=kTo && std::abs(p.side)<=kOwnSide) || !isMotorbike(all[i]) || (std::fabs(p.side) > kSide && !isOwn(all[i]))) continue;
        least = d;
        found = all[i];
    }
    return least < 99.0f;
}

bool readItem(int inventory, const Guid& guid, Item& out) {
    alignas(16) const Guid id = guid;
    out={};
    return inventory && inventory!=-1 && guid.valid() && vh::invoke<bool>(kGetItem, inventory, &id, &out, false) &&
        out.guid == guid && out.item && !out.rest[0];
}

bool findChild(int inventory, const Item& parent, uint32_t slot, Item& out) {
    alignas(16) const Guid from = parent.guid;
    for (uint32_t i = 0; i < std::min(parent.children, 64u); ++i)
        if (vh::invoke<bool>(kGetChild, inventory, &from, i, &out) && out.guid.valid() && out.slot == slot && !out.rest[0] && std::memcmp(out.parent,from.w,16)==0) return true;
    return false;
}

bool physicalStore(Vehicle bike,int& inventory,Item& root,Item& trunk) {
    inventory=vh::invoke<int>(kInventoryFromVehicle,bike);
    if(!inventory || inventory==-1) return false;
    Item found{};
    vh::invoke<void>(kRoot,inventory,&found);
    return readItem(inventory,found.guid,root) && findChild(inventory,root,kTrunkSlot,trunk);
}

// Where this bike's bags are: under the bike in the player's own inventory when it is registered, else in the bike's own.
bool storeOf(const Vehicle& bike, int& inventory, Item& trunk) {
    alignas(16) int32_t where[4] = {};
    alignas(16) Guid own{};
    Item root{};
    vh::invoke<void>(kItemOnEntity, bike, where, &own);
    if (own.valid()) {
        inventory = where[0];
        return readItem(inventory, own, root) && findChild(inventory, root, kTrunkSlot, trunk);
    }
    return physicalStore(bike,inventory,root,trunk);
}

namespace packing { bool awaiting(Vehicle bike); }
#include "additem.h"
#include "memory.h"
// A registered motorbike is linked to the player's list of vehicles, and the game then looks for its bags in that list, which is part of the save. While the player stands behind it
// the link is temporarily taken off so storage goes to the physical vehicle.
constexpr uint64_t kLinkItem = 0x9B10D2F10DC7C11E; // (inventory, object, item)
struct Unlinked { Vehicle bike{}; int32_t inventory = 0; Guid item{}; bool on = false; } g_unlinked;
// When the plugin is unloaded while the link is off (a reload), the game can't be called any more: the link is kept in the process, and the next load puts it back.
constexpr char kLinkKept[] = "SADDLEGEAR_LINK";

void keepLink(const Unlinked* u) {
    char t[160];
    if (!u) return static_cast<void>(SetEnvironmentVariableA(kLinkKept, nullptr));
    uint64_t v[2];
    std::memcpy(v, &u->bike, sizeof v);
    std::snprintf(t, sizeof t, "%llx %llx %x %x %x %x %x", v[0], v[1], static_cast<uint32_t>(u->inventory), u->item.w[0], u->item.w[1], u->item.w[2], u->item.w[3]);
    SetEnvironmentVariableA(kLinkKept, t);
}

void keptLinkBack() {
    char t[160]{};
    if (!GetEnvironmentVariableA(kLinkKept, t, sizeof t)) return;
    keepLink(nullptr);
    uint64_t v[2];
    uint32_t inventory;
    alignas(16) Guid item{};
    if (sscanf_s(t, "%llx %llx %x %x %x %x %x", &v[0], &v[1], &inventory, &item.w[0], &item.w[1], &item.w[2], &item.w[3]) != 7) return;
    Vehicle bike{};
    std::memcpy(&bike, v, sizeof bike);
    if (!ENTITY::DOES_ENTITY_EXIST(bike) || !isMotorbike(bike)) return;
    Item known{};
    alignas(16) Guid current{};
    alignas(16) int ledger[4]{};
    vh::invoke<void>(kItemOnEntity,bike,ledger,&current);
    if(current.valid() || !readItem(static_cast<int>(inventory),item,known)) return;
    vh::invoke<void>(kLinkItem, static_cast<int32_t>(inventory), bike, &item);
    say("own bike: link put back after a reload");
}

void linkBack() {
    if (!g_unlinked.on) return;
    minding(false);
    g_unlinked.on = false;
    g_ownNow = nullptr;
    if (!ENTITY::DOES_ENTITY_EXIST(g_unlinked.bike)) { keepLink(nullptr); return; }
    alignas(16) Guid prior{};
    alignas(16) int ledger[4]{};
    vh::invoke<void>(kItemOnEntity,g_unlinked.bike,ledger,&prior);
    if(prior.valid()) { keepLink(nullptr); return; }
    Item owned{};
    if(!readItem(g_unlinked.inventory,g_unlinked.item,owned)) {
        say("Registration temporarily unavailable, deferring relink.");
        g_unlinked.on=true;
        return;
    }
    alignas(16) const Guid item = g_unlinked.item;
    vh::invoke<void>(kLinkItem, g_unlinked.inventory, g_unlinked.bike, &item);
    alignas(16) int32_t where[4] = {};
    alignas(16) Guid now{};
    vh::invoke<void>(kItemOnEntity, g_unlinked.bike, where, &now);
    if (now == item) keepLink(nullptr);
    else { g_unlinked.on=true; say("Registration not confirmed, deferring relink."); }
}

void unlink(const Vehicle& bike) {
    alignas(16) int32_t where[4] = {};
    alignas(16) Guid own{};
    vh::invoke<void>(kItemOnEntity, bike, where, &own);
    if (!own.valid() || !where[0] || where[0]==-1 || !fitsSavedBags(textOf(own))) return;
    Item existing{},root{};
    if(!readItem(where[0],own,root)) return;
    if(findChild(where[0],root,kTrunkSlot,existing) && existing.children) return;
    g_unlinked = {bike, where[0], own, true};
    keepLink(&g_unlinked);
    ownBike(bike, own);
    alignas(16) const Guid none{};
    vh::invoke<void>(kLinkItem, -1, bike, &none);
    alignas(16) Guid now{};
    vh::invoke<void>(kItemOnEntity, bike, where, &now);
    if(now.valid()) { g_unlinked={}; g_ownNow=nullptr; keepLink(nullptr); say("Registration still linked. No separate storage."); }
}

// Nearby registered bikes use the separate bike inventory while the menu is active.
constexpr float kOwnNear=16.f; // metres

bool isOwn(const Vehicle& bike) { // the player's registered bike, also while its link is off
    if (g_unlinked.on && same(g_unlinked.bike, bike)) return true;
    alignas(16) int32_t where[4] = {};
    alignas(16) Guid own{};
    vh::invoke<void>(kItemOnEntity, bike, where, &own);
    return own.valid();
}

float farFrom(const Vector3& me, const Vehicle& v) {
    const Vector3 c = ENTITY::GET_ENTITY_COORDS(v, TRUE);
    return std::hypot(c.x - me.x, c.y - me.y);
}

void makeStore(const Vehicle& bike) {
    const int inventory = vh::invoke<int>(kInventoryFromVehicle, bike);
    if (inventory == -1 || inventory == 0) vh::invoke<bool>(kMakeInventory, bike);
}

// Bags that were in the bike before it became the player's own (registered at the paint shop) are in no note yet. They are in the bike's own inventory, whatever its link says.
bool holdsBags(const Vehicle& bike) {
    int inventory{};
    Item root{}, trunk{};
    std::vector<BagNote> bags;
    return physicalStore(bike,inventory,root,trunk) && bagsIn(inventory, trunk, bags) && !bags.empty();
}

#include "parked.h"
#include "items.h"

#include "racks.h"
#include "indicators.h"
// The size is read the moment a bike appears, and the player's own bikes appear with the save. So the game's motorbikes get theirs while the game is still loading.
// This is the game's own "data of this model" (it only reads; found through its own check whether a model is a bike).
constexpr uintptr_t kModelRva = 0xBF810;
constexpr uint8_t kModelStart[] = {0x56,0x57,0x55,0x53,0x48,0x85,0xC9,0x74,0x4B,0x44,0x8B,0x15,0xB4,0x64};
uint8_t* modelData(uint64_t key) { // null: not known (yet). Only inside __try
    auto* info = reinterpret_cast<uint8_t* (*)(uint64_t, void*, void*)>(g_base + kModelRva)(key, nullptr, nullptr);
    return info && at64(info,kModelKey)==key && (info[0x99] & 7) == 5 ? info : nullptr; // 5: a vehicle
}

// A plugin's script gets its first turn when the world is there already, and by then the bikes near the player have their storage (measured: 14 seconds after the plugin is loaded).
// So a helper sets the sizes while the game loads. It ends at the script's first turn. The function it calls only reads a table.
HANDLE g_helper = nullptr;
volatile LONG g_helperEnds = 0;

void primeSizes() {
    for (int i = 0; i < 12000 && !g_helperEnds; ++i) {
        Sleep(25);
        const auto base = reinterpret_cast<uintptr_t>(getGameBase());
        if (!saneGame(base) || g_helperEnds) continue;
        __try {
            const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew);
            if (nt->Signature != IMAGE_NT_SIGNATURE || nt->FileHeader.TimeDateStamp != kGameBuild || !matches(base + kModelRva, kModelStart, sizeof kModelStart)) return;
            g_base = base;
            for (const auto& model : fit::bikes)
                if (uint8_t* info = modelData(model.key)) sizeOf(info);
        } __except (EXCEPTION_EXECUTE_HANDLER) { // the game was busy with it: again in a moment
        }
    }
}

DWORD WINAPI sizesWhileLoading(void* owner) {
    try {
        readSettingsOnce();
        primeSizes();
    } catch(...) {
        // The script can still prepare models after joining this worker.
    }
    FreeLibraryAndExitThread(static_cast<HMODULE>(owner),0);
}

void endHelper() {
    if (!g_helper) return;
    InterlockedExchange(&g_helperEnds, 1);
    WaitForSingleObject(g_helper, INFINITE);
    CloseHandle(g_helper);
    g_helper = nullptr;
}

void setSizesEarly() {
    static bool done = false;
    if (done || !lockGame) return; // the lock's functions were checked with the words
    if (!matches(g_base + kModelRva, kModelStart, sizeof kModelStart)) {
        done = true;
        return say("the size of bikes is set later than it should be");
    }
    int found = 0;
    for (const auto& model : fit::bikes) {
        uint8_t* info = nullptr;
        auto* lock = reinterpret_cast<void*>(g_base + kLockObjectRva);
        __try {
            reinterpret_cast<void (*)(void*)>(g_base + kLockRva)(lock);
            __try {
                info = modelData(model.key);
            } __finally {
                reinterpret_cast<void (*)(void*)>(g_base + kUnlockRva)(lock);
            }
            if (!info) continue;
            ++found;
            sizeOf(info);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            done = true;
            return say("a bike's size couldn't be set early");
        }
    }
    if (found < static_cast<int>(std::size(fit::bikes))) return; // not all known yet: again next time
    done = true;
    char t[80];
    std::snprintf(t, sizeof t, "the size of %d motorbikes is set", found);
    say(t);
}
const uint8_t* offered(uint32_t prompt) {
    __try {
        const auto* prompts = reinterpret_cast<const uint8_t*>(at64(reinterpret_cast<const uint8_t*>(g_base), static_cast<uint32_t>(kPromptsRva)));
        if (!prompts) return nullptr;
        const auto* list = reinterpret_cast<const uint8_t*>(at64(prompts, 0xBF8));
        for (uint32_t i = 0, n = std::min(at32(prompts, 0xBF4), 64u); list && i < n; ++i) {
            const auto* p = reinterpret_cast<const uint8_t*>(at64(list, i * 8));
            if (p && at32(p, 0x24) == prompt) return p;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
    return nullptr;
}
#include "stow.h"
#include "packing.h"
#include "required.inc"

struct Buttons {
    uint64_t stow{};
    Vehicle bike{};
    void track(Vehicle v) { if(v!=bike) *this={0,v}; }
    static bool recent(uint64_t t,uint64_t now) { return t && now-t<110; }
} buttons;
bool active{},loading{};
uint64_t lastStep{},lastFitTime{},lastPrepare{};
Ped lastPed{};

void releaseTarget() {
    itemsAway();
    buttons={};
    lendBack();
}
void suspend(bool load) {
    packing::suspend(load);
    if(active) {
        badges::clear();
        releaseTarget();
        if(load) g_ownNow=nullptr;
        linkBack();
        racks::clearAll();
        g_walk.going=false;
        g_bikeCount=0;
        active=false;
    }
    if(load && !loading) {
        loaded();
        std::fill(std::begin(g_parked),std::end(g_parked),Vehicle{});
        SetEnvironmentVariableA(kParkedKept,nullptr);
        g_unlinked={};
        keepLink(nullptr);
    }
    loading=load;
}
// Slots on this bike remain usable by the normal stow/list UI. The chosen
// class is assigned before creation. Guard a previously streamed inventory
// as well, but never block X for the bag list, only the STOW BAG action.
bool full(Vehicle v) {
    int inv{};
    Item trunk{};
    return storeOf(v,inv,trunk) && trunk.children>=settings.stashSize;
}
void controls(uint64_t now) {
    if(!g_given.info) return;
    const auto bike=g_given.bike;
    buttons.track(bike);
    syncLid(true);
    static bool seenLid=false;
    if(lidCount && !seenLid) { seenLid=true; say("Direct access: lid interaction hidden on motorcycle."); }
    const bool stowing=offered(kStowBag)!=nullptr;
    if(stowing) buttons.stow=now;
    const bool atLimit=Buttons::recent(buttons.stow,now) && full(bike);
    if(atLimit) {
        vh::invoke<void>(0xF863094301664992,0,kButtonX,true);
        buttons.stow=0;
    }
    const bool action=pressed(kButtonX);
    if(action) packing::interaction(now);
    if(!atLimit && Buttons::recent(buttons.stow,now) && action && !packing::awaiting(bike)) {
        buttons={};
        stow();
    }
}

bool targetValid(Ped ped) {
    const auto v=g_given.bike;
    if(!g_given.info || !ENTITY::DOES_ENTITY_EXIST(v) || modelOf(v)!=g_given.key ||
        !walking(ped) || vh::invoke<bool>(kIsDead,v) || !(ENTITY::GET_ENTITY_SPEED(v)<.6f) ||
        VEHICLE::GET_PED_IN_VEHICLE_SEAT(v,-1).valid()) return false;
    const auto at=placeAt(v,ENTITY::GET_ENTITY_COORDS(ped,TRUE));
    return at.back>=kKeepFrom && at.back<=kKeepTo && std::abs(at.side)<=kKeepSide;
}
bool acquire(Vector3 me) {
    Vehicle bike{};
    if(!findBike(me,g_bikes,g_bikeCount,bike)) return false;
    if(g_unlinked.on && (bike!=g_unlinked.bike || !g_ownNow)) {
        linkBack();
        if(g_unlinked.on) return false;
    }
    alignas(16) Guid registration{};
    alignas(16) int ledger[4]{};
    if(g_unlinked.on && g_unlinked.bike==bike) registration=g_unlinked.item;
    else vh::invoke<void>(kItemOnEntity,bike,ledger,&registration);
    if(registration.valid() && (!g_decided || !fitsSavedBags(textOf(registration)))) return false;
    sizeOfVehicle(bike);
    if(!give(bike)) return false;
    packing::state.focus=bike;
    if(!g_unlinked.on) unlink(bike);
    makeStore(bike);
    char line[128];
    std::snprintf(line,sizeof line,"At %s %016llX, registered=%d.",fit::profile(g_given.key).name,g_given.key,int(isOwn(bike)));
    say(line);
    return true;
}
// Restore once on approach. Relink as soon as the menu is no longer
// needed, even while riding. The vehicle registration number never changes.
void mindOwn(Vector3 me) {
    if(g_unlinked.on) {
        if(!ENTITY::DOES_ENTITY_EXIST(g_unlinked.bike) || interior(g_unlinked.bike) ||
            !g_ownNow || g_ownNow->ready || g_ownNow->refused || farFrom(me,g_unlinked.bike)>kOwnNear)
            linkBack();
        return;
    }
    if(!g_decided || journalFault) return;
    for(int i=0;i<g_bikeCount;++i) {
        auto bike=g_bikes[i];
        if(farFrom(me,bike)>kOwnNear || !isMotorbike(bike) || interior(bike) || vh::invoke<bool>(kIsDead,bike)) continue;
        alignas(16) Guid id{};
        alignas(16) int where[4]{};
        vh::invoke<void>(kItemOnEntity,bike,where,&id);
        if(!id.valid()) continue;
        const auto key=textOf(id);
        if(!fitsSavedBags(key)) continue;
        const auto at=g_notes.find(key);
        if((at==g_notes.end() || at->second.empty()) && !holdsBags(bike)) continue;
        bool known=false;
        for(auto& o:g_own) if(o.bike==bike && o.id==key && (o.ready || o.refused)) {
            known=true;
            // Another mod (e.g. AutoStash) can repack the physical bags during a drive.
            if(o.ready && !o.refused) observePhysical(o);
            break;
        }
        if(known || VEHICLE::GET_PED_IN_VEHICLE_SEAT(bike,-1).valid()) continue;
        unlink(bike);
        if(g_unlinked.on) {
            packing::state.focus=bike;
            makeStore(bike);
        }
        return;
    }
}

void frame() {
    static int64_t lastClock{};
    static uint64_t checkedAt{};
    keepSizes();
    const auto now=GetTickCount64();
    const auto ped=PLAYER::PLAYER_PED_ID();
    if(!playing(ped) || (active && lastPed!=ped)) {
        suspend(vh::invoke<bool>(kLoadingScreen));
        if(loading) lastClock=0;
        return;
    }
    // On some loading screens the script fiber does not tick at all.
    // A clock rewind must not carry newer bike contents into an old save.
    if(now-checkedAt>=1000) {
        checkedAt=now;
        const auto clock=gameClock();
        const bool rewind=clock>0 && lastClock>clock+5;
        lastClock=clock;
        if(rewind) { suspend(true); return; }
    }
    lastPed=ped;
    active=true;
    loading=false;
    walk();
    const bool step=now-lastStep>=kEveryMs;
    const auto me=ENTITY::GET_ENTITY_COORDS(ped,TRUE);
    if(step) {
        lastStep=now;
        if(now-lastPrepare>2500) { setSizesEarly(); lastPrepare=now; }
        const bool moving=ENTITY::GET_ENTITY_SPEED(ped)>kMovingSpeed;
        lookForBikes(moving ? kLookOnTheMoveMs:kLookEveryMs);
    }
    if(g_given.info && !targetValid(ped)) releaseTarget();
    if(!g_given.info && g_bikeCount && walking(ped)) acquire(me);
    if(step) {
        if(!g_given.info) mindOwn(me);
        const auto start=GetTickCount64();
        minding(true);
        if(GetTickCount64()-start>40) return; // a restore yielded, resample everything
        if(settings.keepParked) keepParked();
    }
    syncItems();
    if(g_given.info) controls(now);
    if(GetTickCount64()-now>75) return; // stow, world may already differ
    if(step) packing::tick(ped,me,now);
    if(now-lastFitTime>=180) {
        lastFitTime=now;
        racks::tick(me);
        if(GetTickCount64()-now>75) return;
    }
    badges::tick(ped,GetTickCount64());
}
// The display features share the plugin's private MinHook instance.
// Each validates its own entry and can work independently.
bool hooksInitialized{};
void stopHooks() {
    itemsAway();
    badges::rider::reset();
    badges::rider::active=false;
    badges::card::hide();
    badges::card::active=false;
    g_itemsHook=false;
    if(hooksInitialized && MH_Uninitialize()==MH_OK) hooksInitialized=false;
}
bool initialize() {
    endHelper();
    if(vh::build()!=kGameBuild || !resolve()) { sizesBack(); say("Unsupported build. Inactive."); return false; }
    for(auto id:required) if(!vh::available(id)) {
        char line[96];
        std::snprintf(line,sizeof line,"Missing native %016llX. Inactive.",id);
        say(line);
        sizesBack();
        return false;
    }
    readSettingsOnce();
    if(!ensureSettingsFile()) say("Could not create SaddleGear.ini. Check the mods folder.");
    if(settings.invalid) say("Invalid INI values. Defaults applied to those settings only.");
    language.read(iniFile.c_str(),L"SaddleGear");
    tr=messages.select(language,vh::invoke<uint32_t>(0x397CA033246E825A));
    retireLegacyPrompt();
    keptLinkBack();
    keptParkedBack();
    racks::afterReload();
    badges::init();
    // ViceHook copies ASIs to a temporary directory on reload. Only the
    // loader path points at the user's persistent mods folder.
    readNotes(vh::dll);
    packing::initialize();
    setSizesEarly();
    if(settings.itemsWheel || settings.showBagIcons || settings.showStashValue) {
        hooksInitialized=MH_Initialize()==MH_OK;
        if(hooksInitialized) {
            if(settings.itemsWheel) makeItemsHook();
            if(settings.showBagIcons) badges::rider::install();
            if(settings.showStashValue) badges::card::install();
        } else say("Display hooks unavailable. Storage remains active.");
    }
    char line[176];
    std::snprintf(line,sizeof line,"AutoPack=%d PackDelayMs=%u RemoveEmptyBags=%d ShowBags=%d ItemsWheel=%d ShowBagIcons=%d ShowStashValue=%d KeepParked=%d",
        settings.autoPack,settings.packDelayMs,settings.removeEmptyBags,settings.showBags,
        settings.itemsWheel,settings.showBagIcons,settings.showStashValue,settings.keepParked);
    say(line);
    std::snprintf(line,sizeof line,"%s active. %u slots, %zu fit profiles, 1.0.2.1.",kVersion,settings.stashSize,std::size(fit::bikes));
    say(line);
    return true;
}
bool guarded(bool first) {
    __try {
        if(first) return initialize();
        frame();
        return true;
    } __except(EXCEPTION_EXECUTE_HANDLER) { return false; }
}
void releaseAfterFault() {
    // No new inventory operation or journal update after an unexpected error.
    g_ownNow=nullptr;
    __try { badges::clear(); } __except(EXCEPTION_EXECUTE_HANDLER) {}
    __try { releaseTarget(); } __except(EXCEPTION_EXECUTE_HANDLER) {}
    __try { linkBack(); } __except(EXCEPTION_EXECUTE_HANDLER) {}
    __try { racks::clearAll(); } __except(EXCEPTION_EXECUTE_HANDLER) {}
    sizesBack();
}
void scriptMain() {
    bool first=true;
    for(;;) {
        bool ok=false;
        try { ok=guarded(first); } catch(...) { ok=false; }
        if(!ok) {
            stopHooks();
            if(g_entity && !first) releaseAfterFault();
            closeNotes();
            if(!first) {
                say("Unexpected game state, suspending storage.");
                vh::notice(tr(saddle::msg::Stopped));
            }
            break;
        }
        first=false;
        WAIT(0);
    }
    for(;;) WAIT(5000);
}
} // namespace

BOOL APIENTRY DllMain(HMODULE module,DWORD reason,LPVOID terminating) {
    if(reason==DLL_PROCESS_ATTACH) {
        if(!vh::load() || GetModuleHandleW(L"BikeStash.asi")) return FALSE;
        pluginModule=module;
        // Keep the worker's module mapped until its last instruction even
        // if the loader is reloaded before the first script tick.
        HMODULE hold{};
        if(GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,reinterpret_cast<LPCWSTR>(module),&hold)) {
            g_helper=CreateThread(nullptr,0,sizesWhileLoading,hold,0,nullptr);
            if(!g_helper) FreeLibrary(hold);
        }
        vh::reg(module,scriptMain);
    } else if(reason==DLL_PROCESS_DETACH && !terminating && vh::unreg) {
        InterlockedExchange(&g_helperEnds,1);
        stopHooks();
        vh::unreg(module);
        // No script natives from DllMain. Restoration of any outstanding
        // inventory link and props is deferred to the new fiber.
        if(!g_helper || WaitForSingleObject(g_helper,0)==WAIT_OBJECT_0) {
            lendBack();
            sizesBack();
        }
        closeNotes();
    }
    return TRUE;
}
