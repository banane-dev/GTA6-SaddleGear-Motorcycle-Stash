#pragma once
#include "pack.hpp"

// Shared by the two ASIs at build time. Each plugin uses its own ViceHook
// bindings. Neither needs to load the other one to measure an item.
namespace stash {
// Item database size-tag order and scale from Merge Da Bags (see NOTICES.txt).
alignas(16) inline constexpr U32 tags[] = {
    0x58229D71,0xC4836E43,0xA26A31FF,0x3ECCEAC2,0x8D2B51EB,0x3F31C960,0xA2497C27,
    0x341B1FCC,0x57ADE6F1,0x645834EA,0xE8B60903,0x244693E3,0x3EB51C2C,0x907E0278,
    0x69C14280,0x1CCC1B16,0x598C1565,0xC53769A2,0xC656D24C
};
inline constexpr int sizes[] = {100,130,200,400,1000,1900,2000,3000,5000,6250,8000,8500,8333,10000,
                                12500,15000,20000,30000,100000};
static_assert(std::size(tags) == std::size(sizes));
template<class Lookup, class Maximum>
inline Rules itemRules(Lookup lookup, Maximum maximum) {
    alignas(16) U32 hit[4] = {UINT32_MAX};
    alignas(16) U32 input[std::size(tags)+1]{};
    std::copy(std::begin(tags),std::end(tags),input);
    if (!lookup(input,std::size(tags),hit) || hit[0] >= std::size(sizes)) return {};
    const int limit = maximum();
    const int size = sizes[hit[0]];
    if (limit <= 0) return {};
    return {size,(std::min)(limit,capacity / size)};
}
} // namespace stash
