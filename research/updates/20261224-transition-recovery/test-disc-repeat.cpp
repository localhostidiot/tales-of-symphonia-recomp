#include "di.cpp"
#include <cstdio>
#include <cstdlib>
using namespace gcrt;
static int tests=0;
void check(bool ok,const char* what){++tests;if(!ok){std::fprintf(stderr,"FAIL #%d: %s\n",tests,what);std::exit(1);}}
void elapse(std::uint64_t ns){advance_virtual_time(now_ns()+ns);run_due_events();}
int main(int argc,char**argv){
 check(argc==4,"args"); unsigned first=unsigned(argv[3][0]-'0'); virtual_time=true;check(memory_init(),"memory init");cpu_init({nullptr,0,0});
 std::string error;setenv("GCRT_TOS_NEXT_DISC",argv[2],1);check(di_open(argv[1],error),error.c_str());di_init();
 gc_ctx c{};c.mem=gc_mem;c.r[4]=0x80400000;auto* id=gcrt::host(c.r[4]);std::memcpy(id,"GQSEAF",6);id[7]=0;
 for(unsigned n=0;n<6;++n){
  unsigned current=first^(n&1), next=1-current;
  id[6]=current;hle_TosRequestDisc(&c,0x80102238u);check(!di.tos_wait_motor_stop,"same disc ignored");
  id[6]=next;hle_TosRequestDisc(&c,0x80102238u);check(di.tos_wait_motor_stop,"accepted alternate disc request");
  elapse(n==1?3500000000ull:250000000ull);check(di.tos_wait_motor_stop,"earlier timeout must not cancel fresh request");check(qa_inserted_index==current&&!(di.read32(4)&1),"no swap without motor stop");
  di.write32(8,0xe3000000);di.write32(0x1c,1);check(di.tos_swap_queued,"queued");elapse(100000000);check(!(di.read32(0x1c)&1),"command finished");
  elapse(620000000);check((di.read32(4)&1)&&movie_mask==0&&qa_inserted_index==current,"lid open, correct old disc");
  elapse(1050000000);check(!(di.read32(4)&1)&&qa_inserted_index==next,"lid closed, new disc");check(movie_mask==(next?31:63),"new disc movie mask");
  std::uint8_t out[8];check(disc_read(0,out,sizeof out)&&std::memcmp(out,"GQSEAF",6)==0&&out[6]==next,"real new disc ID read");
  std::printf("PASS switch %u: disc %u -> %u\n",n+1,current+1,next+1);std::fflush(stdout);
 }
 std::printf("PASS %d checks\n",tests);
}
