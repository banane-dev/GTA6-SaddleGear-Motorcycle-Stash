// Native loadout wheel at the tail of a registered motorcycle. The game skips
// the Items page for bikes. Allow it for the current model while at the rear,
// including when its physical inventory is in use. No custom input or menu.
// Adapted from BikeStash's Items integration. See NOTICES.txt.
#pragma once
#pragma intrinsic(_ReturnAddress)

struct NativeCall { uint64_t* args; uint64_t* answer; int32_t count; }; // how the game hands a native its arguments
constexpr size_t kIsBikeRva = 0x4A89780, kIsBikeIdAt = 70;
constexpr uint8_t kIsBikeStart[] = {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x83, 0x79, 0x10, 0x00, 0x48, 0x89, 0xCE, 0x78, 0x32, 0x48, 0x8D, 0x3D};

bool g_itemsHook{};
void (*g_isBikeOriginal)(NativeCall*) = nullptr;
std::atomic<uint64_t> g_wheelModel{0}; // script threads only read the selected model

uint8_t* g_gameImage = nullptr;

// Other mods ask through the same function and must get the true answer (seen: a VISE script no longer found the bike). They call from a DLL, the game's scripts don't.
bool askedByMod(const void* from) {
    MEMORY_BASIC_INFORMATION where{};
    return VirtualQuery(from, &where, sizeof where) && where.Type == MEM_IMAGE && where.AllocationBase != g_gameImage;
}

void isBikeAnswer(NativeCall* call) { // on the game's script threads: no natives, no waiting
    const void* from = _ReturnAddress();
    const uint64_t model = call->count >= 0 && call->args ? call->args[0] : 0; // read first: the answer may be written over it
    g_isBikeOriginal(call);
    if (call->answer && model && model == g_wheelModel.load(std::memory_order_relaxed) && !askedByMod(from)) *call->answer = 0;
}


// ViceHook 0.3.4 predates hookInstall. Match the build, handler prologue
// and embedded native ID before claiming exactly this one entry.
void makeItemsHook() {
    g_gameImage=reinterpret_cast<uint8_t*>(g_base);
    auto* entry=g_gameImage+kIsBikeRva;
    if(!matches(g_base+kIsBikeRva,kIsBikeStart,sizeof kIsBikeStart) ||
        std::memcmp(entry+kIsBikeIdAt,&kIsBike,sizeof kIsBike))
        return say("Loadout Items unavailable on this build. Storage remains active.");
    void* previous{};
    if(MH_CreateHook(entry,reinterpret_cast<void*>(&isBikeAnswer),&previous)==MH_OK) {
        std::memcpy(&g_isBikeOriginal,&previous,sizeof previous);
        if(MH_EnableHook(entry)==MH_OK) {
            g_itemsHook=true;
            return say("LB loadout: Items page enabled at registered motorcycles.");
        }
    }
    say("Loadout Items unavailable. Wheel handler occupied.");
}
void itemsAway() { g_wheelModel.store(0,std::memory_order_relaxed); }
void syncItems() {
    // The game checks the model before LB opens the wheel. Do not wait
    // for a button or depend on the presence of a storage lid or a bag.
    const bool own=settings.itemsWheel && g_itemsHook && g_given.info && isOwn(g_given.bike);
    g_wheelModel.store(own ? g_given.key:0,std::memory_order_relaxed);
}
