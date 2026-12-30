#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <vector>
namespace pk_geometry {
inline std::uint64_t fast_hash(const std::uint8_t* p,std::size_t n) {
    constexpr std::uint64_t prime=0x9e3779b97f4a7c15ull;
    std::uint64_t h=std::uint64_t(n)*prime;
    while(n>=8){std::uint64_t word;std::memcpy(&word,p,8);h=(h^word)*prime;h=(h<<27)|(h>>37);p+=8;n-=8;}
    std::uint64_t tail=0;if(n)std::memcpy(&tail,p,n);h=(h^tail)*prime;
    h^=h>>30;h*=0xbf58476d1ce4e5b9ull;h^=h>>27;h*=0x94d049bb133111ebull;return h^(h>>31);
}
template<class Hash> bool merge(std::vector<std::uint8_t>& verts,std::vector<std::uint32_t>& indices,std::size_t stride,Hash hash) {
    if(!stride)return false;const std::size_t count=verts.size()/stride;
    if(count<2)return true; if(count>0x7fffffffu)return false;
    // <=50% load, no node allocation. Slots store only stable first-occurrence indices.
    struct Slot {std::uint64_t hash=0;std::uint32_t index=~0u;};
    std::size_t capacity=1;while(capacity<count*2)capacity*=2;
    if(capacity>std::vector<Slot>().max_size())return false;
    std::vector<Slot> slots(capacity);std::vector<std::uint32_t> remap(count);const auto mask=capacity-1;
    std::size_t kept=0;
    for(std::size_t v=0;v<count;++v){const auto* record=verts.data()+v*stride;const auto key=hash(record,stride);auto at=std::size_t(key)&mask;std::uint32_t found;
        for(;;){auto& slot=slots[at];if(slot.index==~0u){found=std::uint32_t(kept);if(kept!=v)std::memcpy(verts.data()+kept*stride,record,stride);slot.hash=key;slot.index=found;++kept;break;}
            if(slot.hash==key&&!std::memcmp(verts.data()+std::size_t(slot.index)*stride,record,stride)){found=slot.index;break;}at=(at+1)&mask;}
        remap[v]=found;
    }
    if(kept!=count){verts.resize(kept*stride);for(auto& i:indices)i=remap[i];}return true;
}
}
