#pragma once
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <intrin.h>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <share.h>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

// ViceHook 0.3.4. No newer import library, loader replacement or VISE dependency.
// Handles and xyz vectors occupy two 64-bit cells, including in arguments.
#pragma pack(push,1)
struct Entity {
    uint64_t a{},b{};
    bool valid() const { return (a|b)!=0; }
    bool operator==(const Entity&) const = default;
};
using Ped=Entity;
using Vehicle=Entity;
using Object=Entity;
struct Vector3 { float x{},y{},z{},w{}; };
#pragma pack(pop)
static_assert(sizeof(Entity)==16 && sizeof(Vector3)==16 && sizeof(void*)==8);

namespace vh {
inline HMODULE dll{};
inline void (*reg)(HMODULE,void(*)()){};
inline void (*unreg)(HMODULE){};
inline void (*wait)(DWORD){};
inline uint32_t (*build)(){};
inline void* (*image)(){};
inline void (*log)(const char*){};
inline void (*notice)(const char*){};
inline BOOL (*available)(uint64_t){};
inline void (*init)(uint64_t){};
inline void (*push)(uint64_t){};
inline uint64_t* (*call)(){};
inline BOOL (*spawn)(uint64_t,Vector3,Object*){};

template<class T> bool bind(const char* name,T& fn) {
    auto p=GetProcAddress(dll,name);
    static_assert(sizeof(p)==sizeof(fn));
    std::memcpy(&fn,&p,sizeof(p));
    return fn!=nullptr;
}
inline bool load() {
    dll=GetModuleHandleW(L"ViceHook.dll");
    return dll && bind("scriptRegister",reg) && bind("scriptUnregister",unreg) &&
        bind("scriptWait",wait) && bind("getGameVersion",build) && bind("getGameBase",image) &&
        bind("logLine",log) && bind("showNotification",notice) && bind("nativeExists",available) &&
        bind("nativeInit",init) && bind("nativePush64",push) && bind("nativeCall",call) && bind("spawnObject",spawn);
}
template<class T> inline void pack(const T& value) {
    static_assert(sizeof(T)<=16 && std::is_trivially_copyable_v<T>);
    uint64_t cells[2]{};
    std::memcpy(cells,&value,sizeof(value));
    push(cells[0]);
    if constexpr(sizeof(T)>8) push(cells[1]);
}
template<class R,class... T> inline R invoke(uint64_t id,T... args) {
    init(id);
    (pack(args),...);
    const auto* cells=call();
    if constexpr(std::is_same_v<R,bool>) return cells && (*cells&255u);
    else if constexpr(!std::is_void_v<R>) {
        R out{};
        if(cells) std::memcpy(&out,cells,sizeof(out));
        return out;
    }
}
}
inline void WAIT(DWORD ms) { vh::wait(ms); }
inline void* getGameBase() { return vh::image(); }
inline void logLine(const char* s) { vh::log(s); }
namespace PLAYER {
inline Ped PLAYER_PED_ID() { return vh::invoke<Entity>(0x6471F11FF69D8A77); }
}
namespace ENTITY {
inline bool DOES_ENTITY_EXIST(Entity v) { return v.valid() && vh::invoke<bool>(0xD1F0E9882BD42914,v); }
inline Vector3 GET_ENTITY_COORDS(Entity v,BOOL alive) { return vh::invoke<Vector3>(0x6C660BB25792A0F9,v,alive); }
inline float GET_ENTITY_HEADING(Entity v) { return vh::invoke<float>(0x91D0AAF83DCF226A,v); }
inline float GET_ENTITY_SPEED(Entity v) { return vh::invoke<float>(0x5ACC207E04945AEF,v); }
inline bool IS_ENTITY_A_MISSION_ENTITY(Entity v) { return vh::invoke<bool>(0xB24B442EEC7E6F09,v); }
inline void SET_ENTITY_AS_MISSION_ENTITY(Entity v,BOOL a,BOOL b) { vh::invoke<void>(0xF7D1A79123E63D77,v,a,b); }
inline Vector3 local(Entity v,Vector3 p) { return vh::invoke<Vector3>(0xD3651963B68394E5,v,p); }
inline Vector3 world(Entity v,Vector3 p) { return vh::invoke<Vector3>(0x4F1ED7B7E7660CD7,v,p); }
inline uint64_t key(Entity e) { return vh::invoke<uint64_t>(0x6DEF2C9A2589560C,e); }
}
namespace PED {
inline bool IS_PED_IN_ANY_VEHICLE(Ped p,BOOL a,BOOL b,BOOL c) { return vh::invoke<bool>(0xE2DA35F466854298,p,a,b,c); }
inline Entity GET_VEHICLE_PED_IS_ENTERING(Ped p,BOOL a) { return vh::invoke<Entity>(0x27C85A0306D96E51,p,a); }
inline Entity GET_VEHICLE_PED_IS_USING(Ped p,BOOL a) { return vh::invoke<Entity>(0xE5D157829F6B52FE,p,a); }
}
namespace VEHICLE {
inline Ped GET_PED_IN_VEHICLE_SEAT(Vehicle v,int seat) { return vh::invoke<Ped>(0x8F49AC9944BF22DD,v,seat); }
}
namespace CLOCK {
inline int GET_CLOCK_YEAR() { return vh::invoke<int>(0x73B5B7451EC9235D); }
inline int GET_CLOCK_MONTH() { return vh::invoke<int>(0x86154E53D2BB1703); }
inline int GET_CLOCK_DAY_OF_MONTH() { return vh::invoke<int>(0x3ABB7F5A20D02869); }
inline int GET_CLOCK_HOURS() { return vh::invoke<int>(0x3D4E6E6637D30DF7); }
inline int GET_CLOCK_MINUTES() { return vh::invoke<int>(0x47DC2440B1E9DDCE); }
inline int GET_CLOCK_SECONDS() { return vh::invoke<int>(0x9D4A0F7F49EFE541); }
}
inline bool playing(Ped p) {
    return ENTITY::DOES_ENTITY_EXIST(p) && !vh::invoke<bool>(0x7736AFC7CCE82124,p,1) &&
        !vh::invoke<bool>(0x6F9A64F38E2B40A7) && vh::invoke<bool>(0x0430B50DC8065BD9) &&
        !vh::invoke<bool>(0xAD6886E212DF34E0) && !vh::invoke<bool>(0x5729033625EDA6F2) &&
        !vh::invoke<bool>(0xFDF92E7C584EED5A);
}
inline bool walking(Ped p) {
    return !PED::IS_PED_IN_ANY_VEHICLE(p,FALSE,FALSE,FALSE) && !PED::GET_VEHICLE_PED_IS_ENTERING(p,FALSE).valid();
}
inline bool pressed(uint32_t button) { return vh::invoke<bool>(0xE224B6D0A7FBE8EF,0,button); }
inline bool interior(Vehicle v) { return vh::invoke<int>(0xA89B909E4BE89767,v)!=0; }
