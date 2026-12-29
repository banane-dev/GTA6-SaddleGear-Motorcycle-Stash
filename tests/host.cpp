// Offline ViceHook 0.3.4 test double. Never install this DLL.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstring>

#define API extern "C" __declspec(dllexport)
using U=uint64_t;
struct Vec {float x,y,z,w;};
void (*entry)(){};
HMODULE owner{};
void *fiber{},*host{},*world{};
int build{},mode{},state{};
bool customOptions{};
U fn{},result[16]{};
DWORD delay{};
API void scriptRegister(HMODULE m,void(*main)()) { owner=m;entry=main; }
API void scriptUnregister(HMODULE m) { if(owner==m){owner=nullptr;entry=nullptr;} }
API void scriptWait(DWORD ms) { delay=ms; SwitchToFiber(host); }
API void logLine(const char* line) {
    if(std::strstr(line,"AutoPack=0 PackDelayMs=3000 RemoveEmptyBags=1 ShowBags=0 ItemsWheel=0 ShowBagIcons=0 ShowStashValue=0 KeepParked=0"))
        customOptions=true;
    if(mode==5) {
        if(customOptions && std::strstr(line,"[SaddleGear] 1.0.1 active. 10 slots, 19 fit profiles, 1.0.2.1.")) state=1;
    } else if(std::strstr(line,"[SaddleGear] 1.0.1 active. 2 slots, 19 fit profiles, 1.0.2.1.")) state=1;
    if(std::strstr(line,"Unsupported build")) state=2;
    if(std::strstr(line,"Missing native")) state=3;
    if(std::strstr(line,"Unexpected game")) state=4;
}
API void showNotification(const char*) { state=5; }
API unsigned getGameVersion() { return build; }
API void* getGameBase() { return world; }
API BOOL spawnObject(U,Vec,void*) { state=6; return FALSE; }
API BOOL nativeExists(U id) { return id && (mode!=3 || id!=0x54F86920946442C7); }
API void nativeInit(U id) { fn=id; }
API void nativePush64(U) {}
API U* nativeCall() {
    std::memset(result,0,sizeof result);
    if(fn==0x6F9A64F38E2B40A7) result[0]=1;
    return result;
}
void WINAPI run(void*) { entry(); SwitchToFiber(host); }
API void setup(void* img,int test) {
    state=0;mode=test;world=img;customOptions=false;
    build=test==2 ? 1794606037:1794606036;
    if(!host) host=ConvertThreadToFiber(nullptr);
}
API int tick() {
    if(!host || !entry || !owner) return -1;
    if(!fiber) fiber=CreateFiber(0,run,nullptr);
    if(!fiber) return -2;
    SwitchToFiber(fiber);
    if(state==1 && delay!=0) return -3;
    return state;
}
API int stop() {
    if(fiber) DeleteFiber(fiber);
    fiber=nullptr;
    return !entry && !owner;
}
