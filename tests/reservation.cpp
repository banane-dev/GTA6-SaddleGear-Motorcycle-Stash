// Test only. Emulate the optional reservation export without running AutoStash.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdint>

#ifndef LEGACY
namespace {
bool granted{};
int claims{};
bool valid=true;
}
extern "C" __declspec(dllexport) BOOL AutoStashReserveBikeV1(uint64_t a,uint64_t b,int inventory) {
    // Match the motorcycle and cargo inventory used by tests/test.cpp.
    ++claims;
    valid=valid && a==8 && b==602 && inventory==12;
    return valid && granted;
}
extern "C" __declspec(dllexport) int setReservation(BOOL allow) {
    granted=allow!=FALSE;
    return valid ? claims:-1;
}
#else
// The legacy case deliberately has no AutoStashReserveBikeV1 export.
extern "C" __declspec(dllexport) void legacyFixture() {}
#endif
