#include "geometry_merge.hpp"
#include <unordered_map>
#include <cstdlib>
#include <cstdio>
#include <chrono>
#include <algorithm>
struct HashLanes {
    std::uint64_t a, b, c, d;
    static std::uint64_t rotate(std::uint64_t x, unsigned r) { return (x << r) | (x >> (64 - r)); }
    HashLanes(const std::uint8_t* p, std::size_t n) {
        constexpr std::uint64_t k = 0x9e3779b97f4a7c15ull;
        a = n; b = k; c = ~k; d = n * k;
        std::size_t i = 0;
        for (; i + 32 <= n; i += 32) {
            std::uint64_t w[4]; std::memcpy(w, p + i, 32);
            a = rotate(a ^ w[0], 29) * k; b = rotate(b ^ w[1], 31) * k;
            c = rotate(c ^ w[2], 27) * k; d = rotate(d ^ w[3], 33) * k;
        }
        for (; i < n; ++i) a = rotate(a ^ p[i], 7) * k;
    }
    std::uint64_t low() const { return rotate(a, 1) ^ rotate(b, 7) ^ rotate(c, 13) ^ rotate(d, 19) ^ (a * b) ^ (c + d); }
    std::uint64_t high() const {
        const auto mix = [](std::uint64_t x) {
            x ^= x >> 32; x *= 0xd6e8feb86659fd93ull; x ^= x >> 32; x *= 0xd6e8feb86659fd93ull; return x ^ (x >> 32);
        };
        std::uint64_t high = mix(a);
        high = mix(high ^ b); high = mix(high ^ c); return mix(high ^ d);
    }
};
// 64 bits suffice: a collision only matters against the same key's previous content.
std::uint64_t hash_bytes(const std::uint8_t* p, std::size_t n) { return HashLanes(p, n).low(); }
template<class Hash> void reference(std::vector<std::uint8_t>& vertices,std::vector<std::uint32_t>& indices,std::size_t stride,Hash hashfn){
    const std::size_t count=vertices.size()/stride;if(count<2)return;std::vector<std::uint32_t> remap(count);
    std::unordered_multimap<std::uint64_t,std::uint32_t> seen;seen.reserve(count);std::size_t kept=0;
    for(std::size_t v=0;v<count;++v){const auto* record=vertices.data()+v*stride;const auto hash=hashfn(record,stride);std::uint32_t found=~0u;const auto range=seen.equal_range(hash);
        for(auto it=range.first;it!=range.second;++it)if(!std::memcmp(vertices.data()+std::size_t{it->second}*stride,record,stride)){found=it->second;break;}
        if(found==~0u){found=std::uint32_t(kept);if(kept!=v)std::memcpy(vertices.data()+kept*stride,record,stride);seen.emplace(hash,found);++kept;}remap[v]=found;}
    if(kept==count)return;vertices.resize(kept*stride);for(auto&i:indices)i=remap[i];}
static std::uint32_t rng=0x51fcd129;std::uint32_t rnd(){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
using V=std::vector<std::uint8_t>;using I=std::vector<std::uint32_t>;
std::pair<V,I> input(unsigned n,unsigned stride,unsigned unique){V v(std::size_t(n)*stride);I i(n*2);for(unsigned a=0;a<n;++a){if(a<unique)for(unsigned b=0;b<stride;++b)v[std::size_t(a)*stride+b]=std::uint8_t(rnd());else std::memcpy(v.data()+std::size_t(a)*stride,v.data()+std::size_t(rnd()%unique)*stride,stride);}for(auto&a:i)a=rnd()%n;return {v,i};}
template<class H> void verify(const V&v,const I&i,unsigned stride,H h){auto a=v,b=v;auto x=i,y=i;reference(a,x,stride,h);if(!pk_geometry::merge(b,y,stride,h)||a!=b||x!=y)std::abort();}
int main(){unsigned cases=0;for(unsigned st: {1u,3u,4u,12u,16u,20u,24u,28u,32u,36u,44u,64u,73u,121u})for(unsigned n:{1u,2u,3u,4u,8u,17u,32u,65u,127u,256u,511u,1024u,4096u})for(unsigned rep=0;rep<8;++rep){auto [v,i]=input(n,st,1+rnd()%n);auto a=v,b=v;auto x=i,y=i;reference(a,x,st,hash_bytes);if(!pk_geometry::merge(b,y,st,pk_geometry::fast_hash)||a!=b||x!=y)std::abort();++cases;if(n<=511){verify(v,i,st,[](auto*,auto){return std::uint64_t(0);});++cases;}}
std::printf("%u exact vertex-byte/index tests PASS (incl complete hash collisions)\n",cases);
for(unsigned n:{8u,32u,64u,128u,512u,2048u,8192u}){unsigned reps=std::max(200u,100000u/n);auto [v,i]=input(n,28,n*3/4);double times[2]={};for(unsigned mode=0;mode<2;++mode)for(unsigned r=0;r<reps;++r){auto a=v;auto x=i;auto st=std::chrono::steady_clock::now();if(mode)pk_geometry::merge(a,x,28,pk_geometry::fast_hash);else reference(a,x,28,hash_bytes);times[mode]+=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-st).count();if(a.empty())std::abort();}std::printf("n=%u old=%.3fus new=%.3fus ratio=%.3f\n",n,times[0]/reps,times[1]/reps,times[1]/times[0]);}
}
