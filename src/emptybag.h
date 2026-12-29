#pragma once
// Included in packing. On standalone vehicle inventories the last transfer
// can leave the donor itself in the game's TAKE BAGS list.
constexpr uint64_t kSlotCount=0x60C53ABAFCC11B47;
constexpr uintptr_t kRemoveOneRva=0x0114A4C0,kRemovalSubmitRva=0x0114A5A0;
constexpr uint8_t kRemoveOneStart[]={0x41,0x56,0x56,0x57,0x53,0x48,0x83,0xEC,0x58,0x48,0x89,0xCF};
constexpr uint8_t kRemovalSubmitStart[]={0x41,0x56,0x56,0x57,0x53,0x48,0x83,0xEC,0x68,0x48,0x89,0xD6};

bool lootSlotEmpty(int inventory,const Guid& key) {
    // invoke<int> normally defaults to zero on a missing native result.
    // A missing result must prevent this particular request.
    vh::init(kSlotCount);
    vh::pack(inventory);
    vh::pack(&key);
    vh::pack(kLootSlot);
    const auto* count=vh::call();
    return count && static_cast<uint32_t>(*count)==0;
}

// Same inventory, GUID, quantity and reason as the game's request at
// +3C033F4. The engine resolves the copy and issues its own transaction.
SubmitResult submitRemoval(int inv,const Guid& engineId) {
    if(!saneGame(g_base) || !matches(g_base+kRemoveOneRva,kRemoveOneStart,sizeof kRemoveOneStart) ||
       !matches(g_base+kRemovalSubmitRva,kRemovalSubmitStart,sizeof kRemovalSubmitStart)) return SubmitResult::Unavailable;
    auto* inventory=locateInventory(g_base,inv);
    if(!inventory) return SubmitResult::Unavailable;
    const auto none=*reinterpret_cast<const uint32_t*>(g_base+kNone);
    auto tx=none;
    using RemoveOne=void(*)(void*,uint32_t*,const Guid*,int64_t,uint32_t);
    reinterpret_cast<RemoveOne>(g_base+kRemoveOneRva)(inventory,&tx,&engineId,1,0x8C646009);
    return tx==none ? SubmitResult::Refused : SubmitResult::Queued;
}

template<auto submit>
SubmitResult releaseEmpty(const Location& p,const stash::Bag& shell) {
    if(!lockGame || !unlockGame || !vh::available(kSlotCount)) return SubmitResult::Unavailable;
    if(!shell.stacks.empty() || !knownBag(shell.kind) || !activePlace(shell.slot) ||
       p.inventory==p.player || !shell.id || shell.id==packId(p.root) || shell.id==packId(p.trunk)) return SubmitResult::Refused;
    auto* mutex=reinterpret_cast<void*>(g_base+kLockObjectRva);
    __try {
        lockGame(mutex);
        __try {
            // Hold the recursive game lock across the final reads and request.
            // Do not infer emptiness from the dollar value or a failed read.
            Item root{},trunk{},bag{};
            int inv{};
            if(!physicalStore(p.bike,inv,root,trunk) || inv!=p.inventory || root.guid!=p.root || trunk.guid!=p.trunk ||
               !trunk.children || trunk.children>settings.stashSize || !findChild(inv,trunk,shell.slot,bag) || packId(bag.guid)!=shell.id ||
               bag.item!=shell.kind || quantityOf(bag)!=1 || bag.children || !listedItem(inv,bag)) return SubmitResult::Refused;
            alignas(16) const auto key=bag.guid;
            if(!(key.w[0]|key.w[1]) || !(key.w[2]|key.w[3]) || !lootSlotEmpty(inv,key)) return SubmitResult::Refused;
            // Script keys store the high 32 bits of each 64-bit word first
            // (the title's conversion at +10FF7B0).
            alignas(16) const Guid engineId{{key.w[1],key.w[0],key.w[3],key.w[2]}};
            return submit(inv,engineId);
        } __finally { unlockGame(mutex); }
    } __except(EXCEPTION_EXECUTE_HANDLER) {
        return SubmitResult::Fault;
    }
}
