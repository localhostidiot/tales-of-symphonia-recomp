#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#define private public
#include "starlet/host/audio_output.hpp"
#undef private
#include "audio_output.cpp"
#include <cassert>
#include <iostream>
int main(){
  starlet::host::AudioOutput::Impl s;
  s.rate=32000; s.start_level=6400; s.ring.reset(7680);
  std::vector<int16_t> in(2*7680);
  for(size_t i=0;i<in.size();++i) in[i]=i%2?int16_t(-24000):int16_t(24000);
  std::vector<int16_t> out(1024,123);
  assert(s.ring.write(in.data(),6300)); s.fill(out.data(),512);
  assert(s.ring.level()==6300 && std::all_of(out.begin(),out.end(),[](auto x){return x==0;}));
  assert(s.ring.write(in.data(),100)); s.fill(out.data(),512);
  assert(std::equal(out.begin(),out.end(),in.begin()));
  while(s.ring.level()>=512) {s.fill(out.data(),512);assert(std::equal(out.begin(),out.end(),in.begin()));}
  auto got=s.ring.level();assert(got==256);
  s.fill(out.data(),512);assert(s.underruns.load()==1 && s.underrun_frames.load()==256);
  assert(out[2*(got-1)]==0 && out[2*(got-1)+1]==0);
  assert(std::all_of(out.begin()+got*2,out.end(),[](auto x){return x==0;}));
  assert(!s.primed.load() && s.recovering);
  for(int j=0;j<12;j++){assert(s.ring.write(in.data(),512));s.fill(out.data(),512);assert(s.underruns.load()==1);assert(std::all_of(out.begin(),out.end(),[](auto x){return x==0;}));}
  assert(s.ring.level()==6144);assert(s.ring.write(in.data(),256));s.fill(out.data(),512);
  assert(s.primed.load() && !s.recovering && out[0]==375 && out[1]==-375);
  assert(std::equal(out.begin()+128,out.end(),in.begin()+128));
  s.fill(out.data(),512);assert(std::equal(out.begin(),out.end(),in.begin()));
  assert(s.underruns.load()==1);std::cout<<"PASS: healthy output bit-exact; one short read; reserve restored without discarding existing queued frames; fade bounded and exact normal output restored.\n";
}