#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <cstring>
// Minimal, non-executable image with the data fields needed for lookup.
// No real game is loaded and no function in the fixture is ever called.
template<class T> T get(HMODULE m,const char* name) {
    auto entry=GetProcAddress(m,name);
    T result{};
    std::memcpy(&result,&entry,sizeof result);
    if(!result) std::exit(2);
    return result;
}
int main(int argc,char** argv) {
    const bool split=argc==2 && !std::strcmp(argv[1],"--plugins");
    const bool configured=split || (argc==2 && !std::strcmp(argv[1],"--configured"));
    HMODULE loader=LoadLibraryW(L"ViceHook.dll");
    if(!loader) return 1;
    auto setup=get<void(*)(void*,int)>(loader,"setup");
    auto tick=get<int(*)()>(loader,"tick");
    auto stop=get<int(*)()>(loader,"stop");
    constexpr size_t length=0xb06d000;
    auto* image=static_cast<uint8_t*>(VirtualAlloc(nullptr,length,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
    if(!image) return 1;
    auto* dos=reinterpret_cast<IMAGE_DOS_HEADER*>(image);
    dos->e_magic=IMAGE_DOS_SIGNATURE;
    dos->e_lfanew=0x100;
    auto* nt=reinterpret_cast<IMAGE_NT_HEADERS64*>(image+0x100);
    nt->Signature=IMAGE_NT_SIGNATURE;
    nt->FileHeader.Machine=IMAGE_FILE_MACHINE_AMD64;
    nt->FileHeader.TimeDateStamp=1794606036;
    nt->OptionalHeader.SizeOfImage=length;
    const uint8_t ent[]={0x56,0x48,0x83,0xEC,0x20,0xE8,0x96,0xCC,0xC7,0xFF,0x48,0x85,0xC0,0x74,0x1E,0x48};
    const uint8_t tags[]={0x89,0xC8,0x25,0x00,0x00,0x3E,0x00,0x3D,0x00,0x00,0x04,0x00};
    const uint8_t lookup[]={0xB8,0xFF,0xFF,0xFF,0xFF,0x85,0xC9,0x74,0x19,0x41,0x89,0xCA};
    std::memcpy(image+0x7ba630,ent,sizeof ent);
    std::memcpy(image+0x4db6340,tags,sizeof tags);
    std::memcpy(image+0x32ebd00,lookup,sizeof lookup);
    const uint8_t lockBytes[]={0x41,0x57,0x41,0x56,0x56,0x57,0x55,0x53,0x48,0x83,0xEC,0x28};
    std::memcpy(image+0x4b40,lockBytes,sizeof lockBytes);
    const uint8_t kUnlockStart[]={0x48,0x8B,0x01,0xFF,0x49,0x10,0x75};
    std::memcpy(image+0x4d9dab0,kUnlockStart,sizeof kUnlockStart);
    const uint8_t kHideStart[]={0x48,0x83,0xEC,0x28,0xE8,0x17,0x0E,0xB9,0xFA,0x48,0x85,0xC0,0x74,0x07,0x80,0x88,0x8C,0,0,0,4};
    std::memcpy(image+0x5e53e10,kHideStart,sizeof kHideStart);
    const uint8_t kDisableStart[]={0x48,0x83,0xEC,0x28,0xE8,0x47,0x01,0x8F,0xFE,0x48,0x85,0xC0,0x74,0x07,0x80,0x88,0x8C,0,0,0,2};
    std::memcpy(image+0x20f4ae0,kDisableStart,sizeof kDisableStart);
    const int scenarios[]={2,3,4,1,1,1};
    for(int scenario:scenarios) {
        if(configured && scenario!=1) continue;
        const int test=configured ? 5:scenario;
        image[0x7ba630]=test==4 ? 0:ent[0];
        setup(image,test);
        auto plugin=LoadLibraryW(split ? L".\\plugins\\SaddleGear.asi" : L".\\SaddleGear.asi");
        if(!plugin) { std::printf("Load failure: %lu\n",GetLastError()); return 3; }
        for(int i=0;i<5;++i) {
            const int status=tick();
            if(status!=(test==4 ? 2:scenario)) {
                std::printf("Loader scenario %d: unexpected status %d\n",test,status);
                return 4;
            }
        }
        if(!FreeLibrary(plugin) || !stop()) return 5;
    }
    VirtualFree(image,0,MEM_RELEASE);
    if(configured) std::puts("Release ASI: 3 custom INI runs passed (10 slots, mixed switches and reload).");
    else std::puts("Release ASI: 6 isolated loader runs passed (incompatible build, missing native, signature mismatch, loading and reload).");
}
