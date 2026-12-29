#pragma once
// A bike's physical trunk is separate even when its registration is back
// on the character. Never use the character inventory as a fallback here.
namespace packing {
constexpr uint64_t kTags=0x3B4847F6025E2FB2,kMaxCount=0x1D895AB517F1AF41;
constexpr uint64_t kPersistent=0xC2AFEF69CD5E1C47,kCharacter=0xE14D40F7F7B2B95D;
constexpr uint64_t optional[]={kTags,kMaxCount,kPersistent,kCharacter};
constexpr uint64_t timeout=6000;

struct Location {
    Vehicle bike{};
    uint64_t model{};
    Ped actor{};
    int player{},inventory{};
    Guid registration{},root{},trunk{};
    bool operator==(const Location&) const=default;
};
#include "emptybag.h"
struct Reading {
    Location where;
    stash::Trunk items;
    std::vector<BagNote> notes;
    bool operator==(const Reading&) const=default;
};
struct Order {
    Location where;
    stash::Move move;
    stash::Ledger before,after;
    uint64_t sent{},matched{};
    bool accepted{};
    std::vector<BagNote> confirmed;
};
struct Cleanup {
    Location where;
    stash::Guid id;
    stash::Ledger contents;
    uint64_t sent{},matched{};
};
struct State {
    Vehicle focus{};
    uint64_t next{},quietUntil{},since{},lastRide{};
    std::optional<Reading> prior;
    std::optional<Order> pending;
    std::optional<Cleanup> cleanup;
    std::set<stash::Guid> refused;
    std::map<stash::Guid,stash::Ledger> rejected;
    bool stopped{};
} state;

bool awaiting(Vehicle bike) {
    return (state.pending && state.pending->where.bike==bike) ||
           (state.cleanup && state.cleanup->where.bike==bike);
}
void suspend(bool load) {
    state.prior.reset();
    state.focus={};
    if(load) {
        state.pending.reset();
        state.cleanup.reset();
        state.refused.clear();
        state.rejected.clear();
    } else if(state.pending) {
        state.pending->matched=0;
        state.pending->sent=GetTickCount64();
    } else if(state.cleanup) {
        state.cleanup->matched=0;
        state.cleanup->sent=GetTickCount64();
    }
}
void interaction(uint64_t now) {
    state.prior.reset();
    state.quietUntil=now+settings.packDelayMs;
}
void initialize() {
    if(!settings.autoPack && !settings.removeEmptyBags) return say("Automatic packing and cleanup disabled.");
    for(auto id:optional) if(!vh::available(id)) {
        state.stopped=true;
        return say("Automatic packing unavailable. Normal storage remains active.");
    }
    const auto mod=GetModuleHandleW(L"AutoStash.asi");
    if(!mod) return say("Automatic packing ready (standalone).");
    say(GetProcAddress(mod,"AutoStashReserveBikeV1") ? "Automatic packing ready with AutoStash reservations." :
        "Automatic packing ready. Legacy AutoStash handles riding.");
}

// Older AutoStash releases can only touch this inventory while driving.
// Give them sole use then, including time to finish a delayed request.
bool reserve(const Location& p,uint64_t now) {
    const auto mod=GetModuleHandleW(L"AutoStash.asi");
    if(!mod) return true;
    const auto entry=GetProcAddress(mod,"AutoStashReserveBikeV1");
    if(!entry) {
        if(VEHICLE::GET_PED_IN_VEHICLE_SEAT(p.bike,-1)==p.actor) state.lastRide=now;
        return !state.lastRide || now-state.lastRide>timeout;
    }
    BOOL (*claim)(uint64_t,uint64_t,int){};
    static_assert(sizeof(claim)==sizeof(entry));
    std::memcpy(&claim,&entry,sizeof claim);
    return claim(p.bike.a,p.bike.b,p.inventory)!=FALSE;
}

stash::Rules measure(uint32_t kind) {
    return stash::itemRules([&](uint32_t* input,size_t count,uint32_t* hit) {
        return vh::invoke<bool>(kTags,kind,input,count,hit,0);
    },[&]{ return vh::invoke<int>(kMaxCount,kind,kLootSlot,0); });
}
// Only an active or recently used motorcycle, or one just restored by
// SaddleGear, can be a target. Never start a move on an NPC's vehicle.
enum class Read { Survey, Preflight, Verify };
bool read(Vehicle bike,Ped actor,Reading& result,Read phase) {
    const bool check=phase!=Read::Survey;
    const bool verifying=phase==Read::Verify;
    auto& p=result.where;
    p.bike=bike;
    p.actor=actor;
    if(!ENTITY::DOES_ENTITY_EXIST(bike) || vh::invoke<bool>(kIsDead,bike)) return false;
    p.model=modelOf(bike);
    if(!isMotorbike(p.model) || interior(bike)) return false;
    Item root{},trunk{};
    if(!physicalStore(bike,p.inventory,root,trunk) || (!verifying && !trunk.children) ||
       (check && !listedItem(p.inventory,trunk))) return false;
    // A single, filled bag has nothing to do. Also handle a lone shell
    // left by a previous version after taking the other bag.
    if(!verifying && trunk.children==1) {
        alignas(16) const Guid id=trunk.guid;
        Item only{};
        if(!vh::invoke<bool>(kGetChild,p.inventory,&id,0,&only) || only.children) return false;
    }
    p.root=root.guid;
    p.trunk=trunk.guid;
    p.player=vh::invoke<int>(kInventoryFromPed,actor);
    if(!p.player || p.player==-1 || p.player==p.inventory || p.root==p.trunk) return false;
    const auto lead=vh::invoke<Entity>(kPersistent,actor);
    if(!lead.valid()) return false;
    const auto who=vh::invoke<uint32_t>(kCharacter,lead);
    if(who!=0x072B3FF4 && who!=0xD058819F) return false;
    if(!verifying) {
        const auto rider=VEHICLE::GET_PED_IN_VEHICLE_SEAT(bike,-1);
        if(rider.valid() ? rider!=actor : !(ENTITY::GET_ENTITY_SPEED(bike)<.6f)) return false;
        if(PED::GET_VEHICLE_PED_IS_ENTERING(actor,FALSE).valid()) return false;
    }
    alignas(16) Guid registration{};
    alignas(16) int ledger[4]{};
    vh::invoke<void>(kItemOnEntity,bike,ledger,&registration);
    if(g_unlinked.on && g_unlinked.bike==bike) {
        if(registration.valid() || g_unlinked.inventory!=p.player) return false;
        registration=g_unlinked.item;
    } else if(registration.valid() && ledger[0]!=p.player) return false;
    p.registration=registration;
    if(registration.valid()) {
        const auto id=textOf(registration);
        Item owned{};
        if(!g_decided || journalFault || !fitsSavedBags(id) || !readItem(p.player,registration,owned) ||
           !std::any_of(std::begin(g_own),std::end(g_own),[&](const Own& o) {
               return o.bike==bike && o.id==id && o.ready && !o.refused;
           })) return false;
    }
    if(!bagsIn(p.inventory,trunk,result.notes,&result.items,check)) return false;
    std::map<uint32_t,stash::Rules> rules;
    for(auto& bag:result.items.bags) for(auto& stack:bag.stacks) {
        auto [it,first]=rules.try_emplace(stack.kind);
        if(first) it->second=measure(stack.kind);
        stack.rules=it->second;
    }
    return result.items.prepare();
}

void report(const Order& q,const char* status) {
    char line[160];
    std::snprintf(line,sizeof line,"Packing %s: %d x %08X, inventory %d, bag %08X -> %08X.",
        status,q.move.count,q.move.kind,q.where.inventory,q.move.from.words[3],q.move.to.words[3]);
    say(line);
}
void verify(Ped ped,uint64_t now) {
    auto& q=*state.pending;
    if(ped!=q.where.actor) {
        report(q,"character changed, no retry");
        state.pending.reset();
        return;
    }
    Reading live;
    bool unchanged=false;
    if(read(q.where.bike,ped,live,Read::Verify) && live.where==q.where) {
        const auto actual=live.items.ledger();
        unchanged=actual==q.before;
        // Another bag may already occupy a freed slot. The emptied donor
        // must be absent and every other expected stack must match exactly.
        const bool extra=!q.after.contains(q.move.from) && !actual.contains(q.move.from) &&
            actual.size()==q.after.size()+1 &&
            std::all_of(q.after.begin(),q.after.end(),[&](const auto& entry) {
                const auto at=actual.find(entry.first);
                return at!=actual.end() && at->second==entry.second;
            });
        if(actual==q.after || extra) {
            if(!q.matched || q.confirmed!=live.notes) {
                q.matched=now;
                q.confirmed=std::move(live.notes);
                return;
            }
            if(now-q.matched<200) return;
            if(q.where.registration.valid()) rememberBags(textOf(q.where.registration),live.notes);
            report(q,extra ? "verified (new bag)" : "verified");
            state.pending.reset();
            state.prior=std::move(live);
            state.since=extra ? now:now-settings.packDelayMs;
            return;
        }
    }
    q.matched=0;
    if(now-q.sent<timeout) return;
    if(unchanged && !q.accepted) {
        state.rejected[packId(q.where.trunk)]=q.before;
        report(q,"rejected, unchanged");
        state.pending.reset();
        return;
    }
    // Keep an ambiguous result out of the journal. Never manufacture a
    // compensating item, remove a bag, or resubmit an unconfirmed move.
    state.stopped=true;
    report(q,"unconfirmed, stopped");
    vh::notice(tr(saddle::msg::Packing));
}
void verifyCleanup(Ped ped,uint64_t now) {
    auto& q=*state.cleanup;
    Reading live;
    if(ped==q.where.actor && read(q.where.bike,ped,live,Read::Verify) && live.where==q.where &&
       std::none_of(live.items.bags.begin(),live.items.bags.end(),[&](const auto& b){return b.id==q.id;})) {
        // A newly stowed bag may already occupy the slot. Every original
        // stack in the other bags must still be accounted for.
        const auto actual=live.items.ledger();
        if(std::all_of(q.contents.begin(),q.contents.end(),[&](const auto& b){
            return actual.contains(b.first) && actual.at(b.first)==b.second;
        })) {
            if(!q.matched) { q.matched=now; return; }
            if(now-q.matched<200) return;
            if(q.where.registration.valid()) rememberBags(textOf(q.where.registration),live.notes);
            say("Empty bag removed. Remaining contents verified.");
            state.cleanup.reset();
            return;
        }
    }
    q.matched=0;
    if(ped==q.where.actor && now-q.sent<timeout) return;
    state.refused.insert(q.id);
    state.cleanup.reset();
    say("Empty bag removal unconfirmed. No retry.");
}

template<auto submit=submitRemoval>
void tick(Ped ped,Vector3 me,uint64_t now) {
    if((!settings.autoPack && !settings.removeEmptyBags) || now<state.next) return;
    if(state.stopped) {
        // An unresolved transfer must not be retried by the other plugin.
        if(state.pending) reserve(state.pending->where,now);
        state.next=now+2000;
        return;
    }
    state.next=now+((state.pending || state.cleanup) ? 200 : 320);
    if(state.cleanup) {
        reserve(state.cleanup->where,now);
        return verifyCleanup(ped,now);
    }
    if(state.pending) {
        reserve(state.pending->where,now);
        return verify(ped,now);
    }
    if(now<state.quietUntil || !g_decided || journalFault) return;
    if(g_given.info) state.focus=g_given.bike;
    else if(g_unlinked.on) state.focus=g_unlinked.bike;
    else if(PED::IS_PED_IN_ANY_VEHICLE(ped,FALSE,FALSE,FALSE)) {
        const auto ridden=PED::GET_VEHICLE_PED_IS_USING(ped,FALSE);
        if(!isMotorbike(ridden) || VEHICLE::GET_PED_IN_VEHICLE_SEAT(ridden,-1)!=ped) {
            state.prior.reset();
            return;
        }
        state.focus=ridden;
        state.lastRide=now;
    }
    const auto bike=state.focus;
    if(!bike.valid()) return;
    if(!ENTITY::DOES_ENTITY_EXIST(bike) || farFrom(me,bike)>kOwnNear) {
        state.focus={};
        state.prior.reset();
        return;
    }
    Reading sample;
    if(!read(bike,ped,sample,Read::Survey) ||
       (!settings.autoPack && std::none_of(sample.items.bags.begin(),sample.items.bags.end(),
           [&](const auto& b){ return b.stacks.empty() && !state.refused.contains(b.id); })) ||
       !reserve(sample.where,now)) {
        state.prior.reset();
        return;
    }
    if(!state.prior || *state.prior!=sample) {
        for(const auto& bag:sample.items.bags) if(!bag.eligible && !bag.stacks.empty()) {
            char line[128];
            std::snprintf(line,sizeof line,"Packing skipped bag %08X: unknown size, invalid limit or excessive fill.",
                bag.id.words[3]);
            say(line);
        }
        state.prior=std::move(sample);
        state.since=now;
        return;
    }
    if(now-state.since<settings.packDelayMs) return;
    auto& items=sample.items;
    const auto& p=sample.where;
    for(const auto& bag:items.bags) if(settings.removeEmptyBags && bag.stacks.empty() && !state.refused.contains(bag.id)) {
        state.prior.reset();
        Reading fresh;
        if(PLAYER::PLAYER_PED_ID()!=ped || !playing(ped) || !read(bike,ped,fresh,Read::Preflight) ||
           fresh!=sample) return;
        omitEmpty(fresh.notes);
        if(p.registration.valid() && g_notes[textOf(p.registration)]!=fresh.notes) return;
        const auto result=releaseEmpty<submit>(p,bag);
        if(result==SubmitResult::Queued) {
            state.cleanup.emplace(Cleanup{p,bag.id,items.ledger(),now});
            say("Empty bag removal queued.");
        } else {
            state.refused.insert(bag.id);
            say(result==SubmitResult::Unavailable ? "Empty bag removal unavailable." :
                result==SubmitResult::Fault ? "Empty bag removal fault. No retry." :
                "Empty bag removal refused. No retry.");
        }
        return;
    }
    if(!settings.autoPack) return;
    const auto blocked=state.rejected.find(items.id);
    if(blocked!=state.rejected.end()) {
        if(blocked->second==items.ledger()) return;
        state.rejected.erase(blocked);
    }
    const auto move=stash::next(items);
    if(!move) { state.next=now+1000; return; }
    // Re-resolve the physical root, all bags and every stack by GUID in
    // this same frame. Nothing yields from this check up to the transfer.
    Reading live;
    if(PLAYER::PLAYER_PED_ID()!=ped || !playing(ped) || !read(bike,ped,live,Read::Preflight) ||
       sample!=live || stash::next(live.items)!=move) {
        state.prior.reset();
        return;
    }
    auto after=stash::predict(items,*move);
    if(!after) return;
    if(p.registration.valid() && g_notes[textOf(p.registration)]!=sample.notes) return;
    state.prior.reset();
    state.pending.emplace(Order{p,*move,items.ledger(),std::move(*after),now,0,false,{}});
    alignas(16) stash::Guid source[2]{move->stack},target[2]{move->to},result[2]{};
    auto& q=*state.pending;
    q.accepted=vh::invoke<bool>(kTransfer,p.inventory,p.inventory,source,
                               int64_t{move->count},target,kLootSlot,result);
    report(q,q.accepted ? "queued":"not accepted");
}
} // namespace packing
