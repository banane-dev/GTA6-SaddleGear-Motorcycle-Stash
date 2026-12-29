#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <tuple>
#include <vector>

namespace stash {
using U32 = std::uint32_t;
using U64 = std::uint64_t;
struct Guid {
    std::array<U32, 4> words{};
    auto operator<=>(const Guid&) const = default;
    explicit operator bool() const { return *this != Guid{}; }
};
static_assert(sizeof(Guid) == 16);
constexpr int capacity = 100000;
constexpr size_t maxStacks = 64; // Per bag. The trunk holds a dynamic list.
struct Rules {
    int size{}, limit{};
    bool operator==(const Rules&) const = default;
};
struct Stack {
    Guid id;
    U32 kind;
    int count;
    Rules rules;
    bool operator==(const Stack&) const = default;
};
using Counts = std::map<U32, int>;
using Ledger = std::map<Guid, Counts>;

struct Bag {
    Guid id;
    U32 kind, slot;
    std::vector<Stack> stacks;
    Counts counts;
    int used{};
    bool eligible{};
    bool operator==(const Bag&) const = default;
    int count(U32 item) const {
        const auto i = counts.find(item);
        return i == counts.end() ? 0 : i->second;
    }
};
struct Trunk {
    Guid id;
    std::vector<Bag> bags;
    bool operator==(const Trunk&) const = default;
    Ledger ledger() const {
        Ledger out;
        for (const Bag& bag : bags)
            if (!bag.counts.empty()) out.emplace(bag.id, bag.counts);
        return out;
    }

    // One bad quantity/identity invalidates this reading. An unmeasurable
    // bag stays in the ledger but cannot be a source or destination.
    bool prepare() {
        if (!id) return false;
        std::set<Guid> seen{id};
        std::map<U32, Rules> catalog;
        std::sort(bags.begin(), bags.end(), [](const Bag& a, const Bag& b) { return a.id < b.id; });
        for (Bag& b : bags) {
            if (!b.id || !seen.insert(b.id).second || b.stacks.size() > maxStacks) return false;
            b.counts.clear();
            b.used = 0;
            b.eligible = !b.stacks.empty();
            std::sort(b.stacks.begin(), b.stacks.end(), [](const Stack& a, const Stack& z) { return a.id < z.id; });
            for (const auto& s : b.stacks) {
                if (!s.id || !seen.insert(s.id).second || !s.kind || s.kind == UINT32_MAX ||
                    s.count <= 0 || s.count > 1000000) return false;
                const auto [it, inserted] = catalog.emplace(s.kind, s.rules);
                if (!inserted && it->second != s.rules) return false;
                int& amount = b.counts[s.kind];
                amount += s.count; // at most 64 x 1,000,000
                const int size = s.rules.size;
                if (size < 100 || size > capacity || amount > s.rules.limit ||
                    s.count > (capacity - b.used) / size) b.eligible = false;
                else b.used += s.count * size;
            }
        }
        return true;
    }
};

struct Move {
    Guid from, to, stack;
    U32 kind;
    int count;
    bool operator==(const Move&) const = default;
};

// Fill denser bags from lighter ones. A move strictly increases the sum of
// squared loads. Replanning from live data cannot oscillate between two bags.
inline std::optional<Move> next(const Trunk& t) {
    std::vector<const Bag*> order;
    // A completely full bag cannot receive anything or donate to a
    // denser bag. Keep it in the ledger but out of the pair search.
    for (const Bag& b : t.bags) if (b.eligible && b.used < capacity) order.push_back(&b);
    std::sort(order.begin(), order.end(), [](const Bag* a, const Bag* b) {
        return a->used != b->used ? a->used > b->used : a->id < b->id;
    });
    const auto firstFit = [&](size_t i,int space) {
        const auto candidate = std::lower_bound(order.begin(),order.begin()+(i-1),capacity-space,
            [](const Bag* b,int load) { return b->used > load; });
        return static_cast<size_t>(candidate-order.begin());
    };
    // Take an exact pair before using a smaller bag as filler. In
    // particular 62.5 + 37.5 + 17.5 should become 100 + 17.5.
    for (size_t i = order.size(); i > 1; --i) {
        const Bag& src = *order[i - 1];
        if (src.used > capacity/2) break;
        if (i<order.size() && order[i]->counts==src.counts && order[i]->stacks.size()==src.stacks.size())
            continue;
        for (size_t j=firstFit(i,src.used); j+1<i; ++j) {
            const Bag& dst = *order[j];
            if (src.used + dst.used != capacity) break;
            if (src.stacks.size()+dst.stacks.size()>maxStacks) continue;
            if (!std::all_of(src.stacks.begin(),src.stacks.end(),[&](const Stack& s) {
                return src.count(s.kind)+dst.count(s.kind)<=s.rules.limit;
            })) continue;
            const auto& s = src.stacks.front();
            return Move{src.id,dst.id,s.id,s.kind,s.count};
        }
    }
    for (size_t i = order.size(); i > 1; --i) {
        const Bag& src = *order[i - 1];
        // The preceding identical source could already try every one of
        // these destinations. Avoid quadratic work on repeated loads.
        if (i<order.size() && order[i]->counts==src.counts) continue;
        int smallest = capacity;
        for (const auto& s : src.stacks) smallest = (std::min)(smallest,s.rules.size);
        std::optional<Move> best;
        std::tuple<bool, bool, int, int, int> score{};
        for (size_t j = firstFit(i,smallest); j + 1 < i; ++j) {
            const Bag& dst = *order[j];
            const int free = capacity - dst.used;
            if (free < 100) continue;
            bool fits = src.used <= free;
            if (fits) for (const Stack& s : src.stacks) {
                if (dst.count(s.kind) + src.count(s.kind) > s.rules.limit) { fits = false; break; }
            }
            for (const Stack& s : src.stacks) {
                const int has = dst.count(s.kind);
                if (!has && dst.stacks.size() >= maxStacks) continue;
                const int n = (std::min)({s.count, free / s.rules.size, s.rules.limit - has});
                if (n <= 0) continue;
                // Prefer a complete consolidation, then an exact fill. Place
                // bulkier units before small ones which fit more gaps.
                const auto rank = std::tuple{fits, n * s.rules.size == free, s.rules.size,
                                             dst.used, n * s.rules.size};
                if (!best || rank > score) {
                    score = rank;
                    best = Move{src.id, dst.id, s.id, s.kind, n};
                }
            }
        }
        if (best) return best;
    }
    return {};
}

// Predict quantities per original bag and item. Stack IDs can be regenerated
// by the game. A source may disappear only after its very last unit moves.
inline std::optional<Ledger> predict(const Trunk& t, const Move& m) {
    if (m.from == m.to || !m.stack || m.count <= 0) return {};
    auto after = t.ledger();
    if (!after.contains(m.from) || !after.contains(m.to)) return {};
    auto& src = after.at(m.from);
    if (!src.contains(m.kind) || src.at(m.kind) < m.count) return {};
    src.at(m.kind) -= m.count;
    if (!src.at(m.kind)) src.erase(m.kind);
    if (src.empty()) after.erase(m.from);
    after.at(m.to)[m.kind] += m.count;
    return after;
}
} // namespace stash
