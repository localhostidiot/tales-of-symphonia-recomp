#include "exi.cpp"
#include <sys/resource.h>
#include <csignal>
#include <cstdlib>
#include <cstdio>
using namespace gcrt;
namespace sc=starlet::card;
int count=0;
void check(bool ok,const char* label){++count;if(!ok){std::fprintf(stderr,"FAIL %d %s\n",count,label);std::exit(1);}}
sc::File file(unsigned char value){sc::File f;f.entry.set_owner("GQSE","AF");f.entry.set_name("audit-save");f.entry.set_length(1);f.entry.set_first_block(5);f.data.assign(sc::block_size,value);return f;}
int main(int argc,char** argv){
 char dir[]="/tmp/tos-save-retry-XXXXXX";check(mkdtemp(dir)!=nullptr,"scratch directory");
 auto* card=new MemoryCard; sc::Console console;check(card->load(dir,sc::Region::usa,0,console),"card load");
 sc::Identity id;check(card->folder->load_identity(id)==sc::ready,"identity");
 auto old=sc::build_image(16,id,{file(0x11)});auto fresh=sc::build_image(16,id,{file(0x22)});check(bool(old)&&bool(fresh),"build images");
 check(card->folder->store_image(old->data(),old->size())==sc::ready,"old save persisted");
 auto persisted=[&](unsigned char value){std::vector<sc::Folder::Stored> f;return card->folder->load_files(f)==sc::ready&&f.size()==1&&f[0].file.data[0]==value;};
 check(persisted(0x11),"old value");
 rlimit original{};check(getrlimit(RLIMIT_FSIZE,&original)==0,"get limit");rlimit limit=original;limit.rlim_cur=1024;std::signal(SIGXFSZ,SIG_IGN);check(setrlimit(RLIMIT_FSIZE,&limit)==0,"inject short write");
 card->image=*fresh;card->flush();{std::unique_lock<std::mutex> lock(card->flushing);card->idle.wait(lock,[&]{return !card->queued&&!card->storing;});}
 check(persisted(0x11),"failed write preserves old data");check(setrlimit(RLIMIT_FSIZE,&original)==0,"remove fault");
 if (argc > 1) {
   auto newer=sc::build_image(16,id,{file(0x33)});check(bool(newer),"newer save image");
   card->image=*newer;card->flush();{std::unique_lock<std::mutex> lock(card->flushing);card->idle.wait(lock,[&]{return !card->queued&&!card->storing;});}
   check(persisted(0x33),"new save persisted");card->finish();check(persisted(0x33),"retry must never roll back newer save");
 } else {card->finish();check(persisted(0x22),"shutdown retries latest failed save after storage recovers");}
 sc::Folder reopened(sc::folder_for(dir,sc::Region::usa,0),0,console,16);std::vector<sc::Folder::Stored> saved;check(reopened.load_files(saved)==sc::ready&&saved.size()==1&&saved[0].file.data[0]==(argc>1?0x33:0x22),"cold reopen retains latest save");
 std::printf("PASS %d checks\n",count);std::fflush(stdout);std::_Exit(0);
}
