#pragma once
#include <cstdint>
#include <cstddef>
#include "rosters.hpp"
namespace formation_observer {
struct Fact { unsigned formation,arena,gameplay,combat; };
inline bool mem1(std::uint32_t p,unsigned n) {
    return !(p&3u)&&p>=0x80000000u&&p<0x81800000u&&n<=0x81800000u-p;
}
template<class R> bool read(R r,Fact& a) {
    if(r(0x800281ecu)!=0x3ce0802du||r(0x800281f4u)!=0x3947b554u||
       r(0x80028210u)!=0x906a0004u||r(0x80028220u)!=0x908a0008u) return false;
    if(r(0x81203908u)!=0x9421ffc0u||r(0x8120390cu)!=0x7c0802a6u||
       r(0x81203928u)!=0x80bf0000u||r(0x8120015cu)!=0x801f0004u||r(0x81200170u)!=0xb0045712u) return false;
    const auto hi=r(0x81203910u),lo=r(0x81203920u);
    if((hi&0xffff0000u)!=0x3ca00000u||(lo&0xffff0000u)!=0x3be50000u)return false;
    const auto pointer=(hi<<16)+std::uint32_t(std::int16_t(lo));
    if(!mem1(pointer,4))return false;
    const auto module=r(0x8035a86cu);
    if(!mem1(module,4)||r(module)!=1)return false;
    const auto pool=r(pointer);
    if(!mem1(pool,0x98980u))return false;
    const unsigned formation=r(0x802cb558u),arena=r(0x802cb55cu);
    if(formation>=std::size_t(sizeof(formation_roster)/sizeof(*formation_roster))||arena>=256||
       (r(pool+0x15710u)&0xffffu)!=formation)return false;
    a={formation,arena,r(pool+0x15700u),r(pool+0x15704u)};
    return true;
}
}
