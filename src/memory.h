// Remembers the bags in the player's own motorbikes, in SaddleGear.bags beside the plugin. Nothing goes in the save.
// The game forgets those bags when the bike is put away or a save is loaded. Which bags belong to the loaded save? Every stow and take changes the player's own
// inventory, and that comes back exactly the same from a save (measured: 2,292 items, same ids and numbers). So the file holds "fingerprint of the inventory -> bags in the bikes".
// A stolen bag that goes in the bike can leave the inventory as it was before, so every line also has the game's own date and time: only lines from before the loaded moment count,
// the latest of them. Nothing in the file for this moment: no bags. Rather a bag lost than a bag twice.
// Included inside plugin.cpp's namespace, after storeOf.
#pragma once

struct Loot {
    uint32_t item; int64_t quantity;
    bool operator==(const Loot&) const=default;
};
struct BagNote {
    uint32_t slot, type; std::string id; std::vector<Loot> loot;
    bool operator==(const BagNote&) const=default;
};
using Notes = std::map<std::string, std::vector<BagNote>>; // the bike's item id -> its bags

// Keep empty shells in physical reads (including putBag's intermediate
// state), but never turn them back into bags on a later save load.
void omitEmpty(std::vector<BagNote>& bags) {
    std::erase_if(bags,[](const BagNote& b){ return b.loot.empty(); });
}

// Native bag positions in order (BikeStash, see BIKESTASH-LICENSES.txt).
constexpr uint32_t kPlaces[] = {kFirstPlace,0x334BDC73,0x56FC23D3,0x487186BE,0x7A26EA28,
                                0x69D54985,0x0082F6E2,0xF2B8DB4E,0xA4F5BFC9,0xB566E0AB};
static_assert(std::size(kPlaces)==2*std::size(Settings::classes));
size_t placeIndex(uint32_t slot) {
    return std::find(std::begin(kPlaces),std::end(kPlaces),slot)-std::begin(kPlaces);
}
bool activePlace(uint32_t slot) { return placeIndex(slot)<settings.stashSize; }
constexpr uint32_t kLootSlot = 0xE2F17C38;
constexpr uint64_t kInventoryFromPed = 0x5C09919CEC2DCB5D, kIsDead = 0x18AFB44582A4E077, kLoadingScreen = 0x6F9A64F38E2B40A7;
constexpr int kMostItems = 20000;
constexpr double kWalkMsAFrame = 0.15; // never more of a frame than this, however much the player owns
constexpr DWORD kWalkEveryMs = 1050, kDecideMs = 6500;
constexpr size_t kMostLines = 20000;

Notes g_notes;                                  // the bags in the player's own bikes, now
// Read the full ten-position journal even when the active motorcycle is smaller.
// Never partially restore, overwrite or repack a snapshot that would lose a bag.
bool capacityWarning{};
bool fitsSavedBags(const std::string& id) {
    const auto saved=g_notes.find(id);
    if(saved==g_notes.end() || std::all_of(saved->second.begin(),saved->second.end(),
       [](const BagNote& bag){ return activePlace(bag.slot); })) return true;
    if(!capacityWarning) {
        capacityWarning=true;
        say("Saved slot exceeds StashSize. Snapshot retained. Set StashSize=10 and restart to unload.");
        vh::notice(tr(saddle::msg::Capacity));
    }
    return false;
}
bool g_decided = false;                         // whether it is known which moment the loaded game comes from
std::wstring g_noteFile;                        // wide: the user name in it can have any letters
struct Moment { int64_t clock; int line; };
std::unordered_map<uint64_t, std::vector<Moment>> g_prints; // fingerprint -> since when in the game, and the number of the bags' line
std::unordered_map<std::string, int> g_lineOf;  // the bags' line -> its number
std::vector<std::string> g_lines;
std::vector<uint64_t> g_carried;                 // every item the player has, from the last whole walk, in order (idOf)
FILE* g_noteOut = nullptr;                      // the file, open for adding

int64_t quantityOf(const Item& i) { int64_t q; std::memcpy(&q, reinterpret_cast<const uint8_t*>(&i) + 0x30, sizeof q); return q; }

std::string textOf(const Guid& g) {
    char t[40];
    std::snprintf(t, sizeof t, "%08X%08X%08X%08X", g.w[0], g.w[1], g.w[2], g.w[3]);
    return t;
}

uint64_t mix(uint64_t h) {
    h = (h ^ (h >> 30)) * 0xBF58476D1CE4E5B9ull;
    h = (h ^ (h >> 27)) * 0x94D049BB133111EBull;
    return h ^ (h >> 31);
}

uint64_t idOf(const Guid& g) {
    uint64_t h = 0;
    for (const uint32_t w : g.w) h = mix(h + w + 1);
    return h;
}

bool carries(const std::string& id) { // an id as textOf writes it
    Guid g{};
    if (sscanf_s(id.c_str(), "%8X%8X%8X%8X", &g.w[0], &g.w[1], &g.w[2], &g.w[3]) != 4) return false;
    return std::binary_search(g_carried.begin(), g_carried.end(), idOf(g));
}

int64_t gameClock() { // seconds in the game's own calendar; only used to compare
    const int64_t days = (CLOCK::GET_CLOCK_YEAR() * 12ll + CLOCK::GET_CLOCK_MONTH()) * 31 + CLOCK::GET_CLOCK_DAY_OF_MONTH();
    return ((days * 24 + CLOCK::GET_CLOCK_HOURS()) * 60 + CLOCK::GET_CLOCK_MINUTES()) * 60 + CLOCK::GET_CLOCK_SECONDS();
}

const Moment* momentOf(uint64_t print, int64_t clock) { // the latest line of this fingerprint that isn't from after CLOCK
    const auto known = g_prints.find(print);
    if (known == g_prints.end()) return nullptr;
    const Moment* best = nullptr;
    for (const Moment& m : known->second)
        if (m.clock <= clock && (!best || m.clock >= best->clock)) best = &m;
    return best;
}

std::string lineOf(const Notes& notes) { // bike=slot,type,id,item*n,item*n;slot,...|bike=...
    std::string s;
    char t[80];
    for (const auto& [bike, bags] : notes) {
        if (bags.empty()) continue;
        if (!s.empty()) s += '|';
        s += bike + '=';
        for (size_t i = 0; i < bags.size(); ++i) {
            std::snprintf(t, sizeof t, "%s%08X,%08X,%s", i ? ";" : "", bags[i].slot, bags[i].type, bags[i].id.c_str());
            s += t;
            for (const Loot& l : bags[i].loot) {
                std::snprintf(t, sizeof t, ",%08X*%lld", l.item, static_cast<long long>(l.quantity));
                s += t;
            }
        }
    }
    return s.empty() ? "-" : s;
}

std::vector<std::string> split(const std::string& s, char by) {
    std::vector<std::string> out;
    size_t from = 0;
    for (size_t at; (at = s.find(by, from)) != std::string::npos; from = at + 1) out.push_back(s.substr(from, at - from));
    out.push_back(s.substr(from));
    return out;
}

bool validId(const std::string& id) {
    return id.size()==32 && id.find_first_not_of("0123456789ABCDEF")==std::string::npos && id.find_first_not_of('0')!=std::string::npos;
}
bool hexKey(const std::string& key) {
    return key.size()==8 && key.find_first_not_of("0123456789ABCDEF")==std::string::npos;
}
bool notesOf(const std::string& line, Notes& out) {
    std::set<std::string> ids;
    out.clear();
    if (line == "-") return true;
    for (const std::string& part : split(line, '|')) {
        const size_t eq = part.find('=');
        if (eq != 32) return false;
        const std::string key=part.substr(0,eq);
        if(!validId(key) || out.contains(key) || out.size()>=256) return false;
        auto& bags = out[key];
        for (const std::string& one : split(part.substr(eq + 1), ';')) {
            const auto f = split(one, ',');
            if (f.size()<3 || f.size()>67 || !validId(f[2]) || !ids.insert(f[2]).second ||
                !hexKey(f[0]) || !hexKey(f[1]) || bags.size()>=std::size(kPlaces)) return false;
            BagNote bag{static_cast<uint32_t>(std::strtoul(f[0].c_str(), nullptr, 16)), static_cast<uint32_t>(std::strtoul(f[1].c_str(), nullptr, 16)), f[2], {}};
            if (placeIndex(bag.slot)==std::size(kPlaces) || !bag.type ||
                std::any_of(bags.begin(),bags.end(),[&](const BagNote& prior){ return bag.slot==prior.slot; })) return false;
            for (size_t i = 3; i < f.size(); ++i) {
                const size_t star = f[i].find('*');
                if (star!=8 || !hexKey(f[i].substr(0,star)) || f[i].size()>16 ||
                    f[i].find_first_not_of("0123456789",9)!=std::string::npos) return false;
                const Loot l{static_cast<uint32_t>(std::strtoul(f[i].c_str(), nullptr, 16)), std::strtoll(f[i].c_str() + 9, nullptr, 10)};
                if (!l.item || l.quantity < 1 || l.quantity > 1000000 || (!bag.loot.empty() && l.item<=bag.loot.back().item)) return false;
                bag.loot.push_back(l);
            }
            bags.push_back(bag);
        }
        // Validate duplicate slots and IDs before filtering older snapshots.
        omitEmpty(bags);
    }
    return true;
}

int numberOf(const std::string& line, FILE* f) {
    const auto [at, isNew] = g_lineOf.emplace(line, static_cast<int>(g_lines.size()));
    if (isNew) {
        g_lines.push_back(line);
        if (f) std::fprintf(f, "B %d %s\n", at->second, line.c_str());
    }
    return at->second;
}

// B stores a snapshot and F links it to an inventory and game time.
// Validate the full file before compacting it. A damaged history is never
// replaced with an empty file or used as an inventory source.
bool journalFault=false;
void storageWarning() {
    if(journalFault) return;
    journalFault=true;
    say("SaddleGear.bags could not be read or written. Inspect before saving.");
    vh::notice(tr(saddle::msg::BagFile));
}
template<class T> bool parseNumber(const std::string& field,T& out,int base=10) {
    const auto* end=field.data()+field.size();
    const auto n=std::from_chars(field.data(),end,out,base);
    return n.ptr==end && n.ec==std::errc{};
}
void loadJournal() {
    std::ifstream in(g_noteFile.c_str());
    if (!in) {
        if(GetFileAttributesW(g_noteFile.c_str())!=INVALID_FILE_ATTRIBUTES) storageWarning();
        return;
    }
    std::unordered_map<int, std::string> bags;
    struct Print { uint64_t print; int line; int64_t clock; };
    std::vector<Print> prints;
    for (std::string l; std::getline(in, l);) {
        if(l.starts_with("SaddleGear: ") || l.empty()) continue;
        if(l.size()>4*1024*1024) return storageWarning(); // up to 256 bikes x 10 bags x 64 stacks
        const auto f=split(l,' ');
        Notes test;
        Print p{};
        if(f.size()==3 && f[0]=="B" && parseNumber(f[1],p.line) && p.line>=0 &&
           notesOf(f[2],test) && bags.emplace(p.line,f[2]).second) continue;
        if(f.size()==4 && f[0]=="F" && f[1].size()==16 && parseNumber(f[1],p.print,16) &&
           parseNumber(f[2],p.line) && bags.contains(p.line) && parseNumber(f[3],p.clock) && p.clock>=0) {
            prints.push_back(p);
            continue;
        }
        return storageWarning();
    }
    if(!in.eof()) return storageWarning();
    in.close();
    const std::wstring fresh = g_noteFile + L".new";
    FILE* out = nullptr;
    if (_wfopen_s(&out, fresh.c_str(), L"w") || !out) return storageWarning();
    std::fprintf(out, "SaddleGear: Keep this file with your saves to retain the bags on registered motorcycles.\n");
    for (size_t i = prints.size() > kMostLines ? prints.size() - kMostLines : 0; i < prints.size(); ++i) {
        const auto b = bags.find(prints[i].line);
        if (b == bags.end()) continue;
        const int n = numberOf(b->second, out);
        g_prints[prints[i].print].push_back({prints[i].clock, n});
        std::fprintf(out, "F %016llX %d %lld\n", static_cast<unsigned long long>(prints[i].print), n, static_cast<long long>(prints[i].clock));
    }
    const bool whole = !std::ferror(out);
    if (std::fclose(out)!=0 || !whole || !MoveFileExW(fresh.c_str(),g_noteFile.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
        storageWarning();
}
void readNotes() {
    // Older builds stored notes next to ViceHook.dll, even under VISE.
    // Keep an existing journal in place. Never silently merge two histories.
    const auto dir = modhost::folder(iniFile);
    if (dir.empty()) return storageWarning();
    g_noteFile = dir + L"SaddleGear.bags";
    const auto oldDir = modhost::folder(modhost::modulePath(vh::dll));
    const auto previous = oldDir + L"SaddleGear.bags";
    if (!oldDir.empty() && _wcsicmp(dir.c_str(),oldDir.c_str()) && modhost::regular(previous)) {
        if (modhost::regular(g_noteFile)) {
            say("Two SaddleGear.bags journals found. Keep only the correct one before using storage.");
            return storageWarning();
        }
        g_noteFile = previous;
        say("Using the existing SaddleGear.bags next to ViceHook.dll.");
    }
    loadJournal();
}

void closeNotes() {
    if (g_noteOut) std::fclose(g_noteOut);
    g_noteOut = nullptr;
}

void note(uint64_t print) {
    if(journalFault) return;
    const std::string line = lineOf(g_notes);
    if (g_noteFile.empty() || (g_lines.empty() && line == "-")) return; // no file until a bag goes in an own bike
    const int64_t clock = gameClock();
    const Moment* known = momentOf(print, clock);
    if (known ? g_lines[known->line] == line : line == "-") return; // a moment that isn't in the file means no bags anyway
    if (!g_noteOut) g_noteOut = _wfsopen(g_noteFile.c_str(), L"a", _SH_DENYWR); // others may read it meanwhile
    FILE* f = g_noteOut;
    if (!f) return storageWarning();
    const int n = numberOf(line, f);
    g_prints[print].push_back({clock, n});
    std::fprintf(f, "F %016llX %d %lld\n", static_cast<unsigned long long>(print), n, static_cast<long long>(clock));
    if (std::fflush(f)!=0 || std::ferror(f)) { closeNotes(); storageWarning(); }
}

// Reads the player's whole inventory, a few items a frame, and makes the fingerprint. The order of the items doesn't matter.
struct Walk {
    int inventory = 0, seen = 0;
    std::vector<Item> todo; // read already; what is in them isn't
    uint32_t child = 0;     // the next one to read of the last in todo
    std::vector<uint64_t> ids;
    uint64_t print = 0, last = 0;
    DWORD next = 0, since = 0;
    int64_t born = 0; // the game's clock when this game was first seen
    bool going = false, loading = true;
} g_walk;

void forgetOwn();

void loaded() { // another game may be there now
    capacityWarning=false;
    say("loading screen: which save is it?");
    forgetOwn();
    g_walk = Walk{};
    g_decided = false;
    g_notes.clear();
    g_carried.clear();
}

void walked() { // a whole walk is done
    const DWORD now = GetTickCount();
    const bool same = g_walk.print == g_walk.last;
    g_walk.last = g_walk.print;
    std::sort(g_walk.ids.begin(), g_walk.ids.end());
    g_carried.swap(g_walk.ids);
    const Moment* known = momentOf(g_walk.print, g_decided ? gameClock() : g_walk.born);
    if (known) {
        Notes was;
        if (notesOf(g_lines[known->line], was) && (!g_decided || lineOf(was) != lineOf(g_notes))) {
            if (g_decided && !g_walk.loading) return note(g_walk.print); // same moment, other bags: what was seen on the bikes counts
            g_notes = was;
            say(was.empty() ? "this save: no bags in your own bikes" : "this save: your own bikes have bags");
        }
        g_decided = true;
        g_walk.loading = false;
    } else if (!g_decided) {
        if (!g_walk.since) g_walk.since = now;
        if (!same || now - g_walk.since < kDecideMs) return;
        say(g_prints.empty() ? "no bags in your own bikes yet" : "no bags noted for this save (normal when your own bikes had none)");
        g_decided = true;
        g_walk.loading = false;
    }
    note(g_walk.print);
}

// Only for players who have, or had, bags in their own motorbikes. For everyone else there is nothing to look up and nothing to note.
// It must go on also while there are NO bags (0.9.24 stopped then, wrongly): the same inventory can come back later, and an older line would give it its old bags again.
bool remembers() {
    return !g_prints.empty() || std::any_of(g_notes.begin(), g_notes.end(), [](const auto& n) { return !n.second.empty(); });
}

void seen(const Item& i) { // one item: into the fingerprint, and what is in it waits
    uint64_t h = idOf(i.guid);
    g_walk.ids.push_back(h);
    h = mix(h + i.item);
    h = mix(h + i.slot);
    h = mix(h + static_cast<uint64_t>(quantityOf(i)));
    g_walk.print += h;
    ++g_walk.seen;
}

int64_t ticksNow() { LARGE_INTEGER t; QueryPerformanceCounter(&t); return t.QuadPart; }
int64_t ticksOf(double ms) {
    static const int64_t second = [] { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return f.QuadPart; }();
    return static_cast<int64_t>(static_cast<double>(second) * ms / 1000.0);
}

void walk() { // every frame
    if (vh::invoke<bool>(kLoadingScreen)) {
        if (!g_walk.loading) loaded();
        return;
    }
    if (!remembers()) {
        g_walk.going = false;
        if (g_decided || !PLAYER::PLAYER_PED_ID().valid()) return;
        if (!g_walk.since) g_walk.since = GetTickCount();

        say("no bags in your own bikes yet");
        g_decided = true;
        g_walk.loading = false;
        return;
    }
    if (!g_walk.going) {
        if (GetTickCount() < g_walk.next) return;
        g_walk.next = GetTickCount() + kWalkEveryMs;
        const Ped ped = PLAYER::PLAYER_PED_ID();
        if (!ped.valid()) return;
        g_walk.inventory = vh::invoke<int>(kInventoryFromPed, ped);
        if (g_walk.inventory == -1 || g_walk.inventory == 0) return;
        if (!g_walk.born) g_walk.born = gameClock();
        Item at{};
        alignas(16) Guid top{};
        vh::invoke<void>(kRoot, g_walk.inventory, &at);
        top = at.guid;
        for (int i = 0; i < 12 && top.valid(); ++i) {
            if (!readItem(g_walk.inventory, top, at)) return;
            Guid up;
            std::memcpy(up.w, at.parent, sizeof up.w);
            if (!up.valid()) break;
            top = up;
        }
        if (!top.valid() || !(at.guid == top)) return;
        g_walk.todo.assign(1, at);
        g_walk.child = 0;
        g_walk.ids.clear();
        g_walk.print = 0;
        g_walk.seen = 0;
        seen(at);
        g_walk.going = true;
    }
    // One question to the game per item, and the clock decides when to go on in the next frame.
    for (const int64_t until = ticksNow() + ticksOf(kWalkMsAFrame); !g_walk.todo.empty();) {
        const Item& in = g_walk.todo.back();
        if(in.children>kMostItems) { g_walk.going=false; return; }
        if (g_walk.child >= in.children) {
            g_walk.todo.pop_back();
            g_walk.child = 0;
            continue;
        }
        alignas(16) const Guid from = in.guid;
        Item c{};
        const bool there = vh::invoke<bool>(kGetChild, g_walk.inventory, &from, g_walk.child, &c) && c.guid.valid();
        ++g_walk.child;
        if (!there || std::memcmp(c.parent,from.w,16)!=0) { g_walk.going=false; return; }
        {
            if (g_walk.seen >= kMostItems) {
                g_walk.going = false;
                return;
            }
            seen(c);
            if (c.children) g_walk.todo.insert(g_walk.todo.end() - 1, c); // under the one that is being read
        }
        if (ticksNow() >= until) break;
    }
    if (!g_walk.todo.empty()) return;
    g_walk.going = false;
    walked();
    g_walk.next = GetTickCount() + kWalkEveryMs; // a rest after each whole reading, also where reading is slow
}

bool knownBag(uint32_t type) {
    return type==0x0F8B3AA4 || type==0x8C703474 || type==0x970D49AE;
}
stash::Guid packId(const Guid& id) {
    return {{id.w[0],id.w[1],id.w[2],id.w[3]}};
}
bool listedItem(int inventory,const Item& listed) {
    Item live{};
    return readItem(inventory,listed.guid,live) && live.item==listed.item &&
        live.slot==listed.slot && live.children==listed.children && quantityOf(live)==quantityOf(listed) &&
        !std::memcmp(live.parent,listed.parent,sizeof live.parent);
}
// A packing read additionally captures individual stack IDs. The journal
// still uses the original, sorted totals per item and per physical slot.
bool bagsIn(int inventory, const Item& trunk, std::vector<BagNote>& out,
            stash::Trunk* packing=nullptr, bool recheck=false) {
    out.clear();
    alignas(16) const Guid from = trunk.guid;
    if (trunk.children>settings.stashSize || !from.valid()) return false;
    if (packing) *packing={packId(from),{}};
    for (uint32_t i = 0; i < trunk.children; ++i) {
        Item bag{};
        if (!vh::invoke<bool>(kGetChild, inventory, &from, i, &bag) || !bag.guid.valid() || bag.children > 64 ||
            !bag.item || bag.rest[0] || std::memcmp(bag.parent,from.w,16)!=0 || quantityOf(bag)!=1 ||
            !activePlace(bag.slot)) return false;
        const auto bagId=textOf(bag.guid);
        if(std::any_of(out.begin(),out.end(),[&](const BagNote& prior) {
            return bag.slot==prior.slot || bagId==prior.id;
        })) return false;
        if (recheck && !listedItem(inventory,bag)) return false;
        if (packing) packing->bags.push_back({packId(bag.guid),bag.item,bag.slot,{},{}});
        BagNote n{bag.slot, bag.item, bagId, {}};
        alignas(16) const Guid in = bag.guid;
        for (uint32_t k = 0; k < bag.children; ++k) {
            Item l{};
            if (!vh::invoke<bool>(kGetChild, inventory, &in, k, &l) || !l.item || l.children || quantityOf(l) < 1 ||
                !l.guid.valid() || l.rest[0] || l.slot!=kLootSlot || std::memcmp(l.parent,in.w,16)!=0 || quantityOf(l)>1000000) return false;
            if (recheck && !listedItem(inventory,l)) return false;
            if (packing) packing->bags.back().stacks.push_back({packId(l.guid),l.item,static_cast<int>(quantityOf(l)),{}});
            const auto same = std::find_if(n.loot.begin(), n.loot.end(), [&](const Loot& x) { return x.item == l.item; });
            if (same != n.loot.end()) {
                same->quantity += quantityOf(l);
                if(same->quantity>1000000) return false;
            }
            else n.loot.push_back({l.item, quantityOf(l)});
        }
        std::sort(n.loot.begin(), n.loot.end(), [](const Loot& a, const Loot& b) { return a.item < b.item; });
        if (n.loot.empty() && !knownBag(bag.item)) return false;
        out.push_back(n);
    }
    std::sort(out.begin(), out.end(), [](const BagNote& a, const BagNote& b) { return a.slot < b.slot; });
    return true;
}

// Puts one remembered bag back, with the game's own request, and checks what came of it.
enum class Put { Done, Taken, Refused, Failed }; // Taken: a bag is in that place already. Refused: nothing was asked of the game, so nothing can come of it
template<auto add=submitAdd>
Put putBag(const Vehicle& bike, const BagNote& note_) {
    int inventory = 0;
    Item trunk{}, bag{};

    const auto actor=PLAYER::PLAYER_PED_ID();
    if (!playing(actor) || !storeOf(bike, inventory, trunk)) return Put::Refused;
    if(!activePlace(note_.slot) || trunk.children>=settings.stashSize) return Put::Taken;
    const auto target=trunk.guid;
    const int original=inventory;
    if (findChild(inventory, trunk, note_.slot, bag)) return Put::Taken;
    if (add(inventory, trunk.guid, note_.slot, note_.type, 1) != SubmitResult::Queued) return Put::Refused;
    bool there = false;
    for (int i = 0; i < 100 && !there; ++i) { // 5 s: a second request after a late answer would make the bag twice
        WAIT(50);
        if (!ENTITY::DOES_ENTITY_EXIST(bike)) return Put::Failed;
        if (actor!=PLAYER::PLAYER_PED_ID() || !playing(actor) || !storeOf(bike,inventory,trunk) || inventory!=original || !(trunk.guid==target)) return Put::Failed;
        there=findChild(inventory,trunk,note_.slot,bag) && bag.item==note_.type;
    }
    if (!there) return Put::Failed;
    WAIT(100);
    std::vector<BagNote> now;
    const auto has = [&](uint32_t item) -> int64_t {
        if (actor!=PLAYER::PLAYER_PED_ID() || !playing(actor) || !ENTITY::DOES_ENTITY_EXIST(bike) || !storeOf(bike, inventory, trunk) ||
            inventory!=original || !(trunk.guid==target) || !bagsIn(inventory, trunk, now)) return -1;
        for (const BagNote& b : now)
            if (b.slot == note_.slot && b.id==textOf(bag.guid)) {
                for (const Loot& l : b.loot)
                    if (l.item == item) return l.quantity;
                return 0;
            }
        return -1;
    };
    for (const Loot& l : note_.loot) {
        int64_t have = has(l.item);
        while (have >= 0 && have < l.quantity) {
            const int64_t before = have;
            if (add(inventory, bag.guid, kLootSlot, l.item, static_cast<int32_t>(std::min<int64_t>(l.quantity - have, kMaxAddition))) != SubmitResult::Queued) return Put::Failed;
            for (int i = 0; i < 40 && have == before; ++i) {
                WAIT(50);
                have = has(l.item);
            }
            if (have <= before) return Put::Failed;
        }
        if (have != l.quantity) {
            char t[120];
            std::snprintf(t, sizeof t, "a remembered bag: %08X %lld, should be %lld", l.item, static_cast<long long>(have), static_cast<long long>(l.quantity));
            say(t);
            return Put::Failed;
        }
    }
    return Put::Done;
}

struct Own { Vehicle bike{}; std::string id; bool ready = false, refused = false; } g_own[8];
int g_ownNext = 0;
Own* g_ownNow = nullptr; // the own bike the player stands behind

void forgetOwn() {
    for (Own& o : g_own) o = Own{};
    g_ownNow = nullptr;
}

void ownBike(const Vehicle& bike, const Guid& item) {
    g_ownNow = nullptr;
    for (Own& o : g_own) if (o.bike == bike && o.id==textOf(item)) g_ownNow = &o;
    if (!g_ownNow) {
        g_ownNow = &g_own[g_ownNext++ % static_cast<int>(std::size(g_own))];
        *g_ownNow = Own{bike, textOf(item)};
    }
}

void rememberBags(const std::string& id,std::vector<BagNote> now) {
    if(!fitsSavedBags(id)) return;
    omitEmpty(now);
    auto& kept=g_notes[id];
    if(kept==now) return;
    kept=std::move(now);
    say(kept.empty() ? "own bike: no bags in it now" : "own bike: its bags are noted");
    g_walk.going=false;
    g_walk.next=0;
}

// Every step while the player stands behind an own bike: first the remembered bags go in, then what is in it is noted.
template<auto add=submitAdd>
void minding(bool mayWait) {
    for (Own& o : g_own)
        if (o.bike.valid() && ENTITY::DOES_ENTITY_EXIST(o.bike) && vh::invoke<bool>(kIsDead, o.bike)) {
            if (g_decided && fitsSavedBags(o.id) && g_notes.erase(o.id)) say("your own bike is wrecked: its bags are gone");
            if (g_ownNow == &o) g_ownNow = nullptr;
            o = Own{};
        }
    if (!g_ownNow || !g_decided || g_ownNow->refused || journalFault || packing::awaiting(g_ownNow->bike) ||
        !ENTITY::DOES_ENTITY_EXIST(g_ownNow->bike) || !fitsSavedBags(g_ownNow->id)) return;
    int inventory = 0;
    Item trunk{};
    std::vector<BagNote> now;
    const bool stored = storeOf(g_ownNow->bike, inventory, trunk);

    if (!stored || !bagsIn(inventory, trunk, now)) return;
    if (!g_ownNow->ready) {
        if (!mayWait) return;
        const auto was = g_notes.find(g_ownNow->id);
        // A non-empty live compartment is authoritative even when an item
        // was re-keyed or moved between slots during an ASI reload.
        if (was != g_notes.end() && now.empty()) {
            int put = 0, left = 0;
            const std::vector<BagNote> bags = was->second; // copied: putBag waits
            for (const BagNote& b : bags) {
                if (carries(b.id)) { ++left; continue; }
                const Put how = putBag<add>(g_ownNow->bike, b);
                if (how != Put::Done) {
                    g_ownNow->refused=true;
                    say("Bag recovery incomplete. Saved snapshot retained, no automatic retry.");
                    vh::notice(tr(saddle::msg::Restore));
                    return;
                }
                ++put;
            }
            char t[100];
            std::snprintf(t, sizeof t, "remembered bags put back: %d, left out: %d", put, left);
            say(t);
            if (!ENTITY::DOES_ENTITY_EXIST(g_ownNow->bike) ||
                !storeOf(g_ownNow->bike, inventory, trunk) || !bagsIn(inventory, trunk, now)) return;
        }
        g_ownNow->ready = true;
    }
    rememberBags(g_ownNow->id,std::move(now));
}
// Only trust complete, nonempty readings here. Empty readings during
// registration changes are ambiguous. A real withdrawal happens in minding().
void observePhysical(const Own& o) {
    if(packing::awaiting(o.bike) || !fitsSavedBags(o.id)) return;
    int inv{};
    Item root{},trunk{};
    std::vector<BagNote> snapshot;
    if(!physicalStore(o.bike,inv,root,trunk) ||
        !bagsIn(inv,trunk,snapshot)) return;
    omitEmpty(snapshot);
    if(snapshot.empty()) return;
    rememberBags(o.id,std::move(snapshot));
}
