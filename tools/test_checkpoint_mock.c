// SPDX-License-Identifier: GPL-3.0-only
// Synthetic firmware ABI only: no game content, CRIU, or state writes.
#define _GNU_SOURCE
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <dlfcn.h>
#include <unistd.h>
#include <poll.h>
#include <string.h>
struct Part {const char*name;int order;void*ctx;bool(*can)(void*,char*,size_t);bool(*let_go)(void*,const char*,char*,size_t);bool(*take_back)(void*,const char*,char*,size_t);};
static struct Part parts[4];
static unsigned reg, swaps, phase, accepted;
static int fds[2];
__attribute__((constructor)) static void init(void) {
    if(pipe(fds)) abort();
    char b[64]; snprintf(b,sizeof b,"%d,%d",fds[0],fds[1]);
    setenv("ZY_STATE_FDS",b,1);
}
int ZY_StateAdd(const struct Part*p) {
    if(reg>=4||(reg&&parts[reg-1].order>=p->order)) abort();
    parts[reg++]=*p; return 0;
}
void SDL_GL_SwapWindow(void*w) {
    void(*next)(void*)=dlsym(RTLD_NEXT,"SDL_GL_SwapWindow"); if(!next) abort();
    if(reg==2) {
        char why[300]={0};
        if(parts[0].order!=10||parts[1].order!=50) abort();
        if(parts[0].can(parts[0].ctx,why,sizeof why)&&parts[1].can(parts[1].ctx,why,sizeof why)) {
            ++accepted;
            // Add a request after a completed present; renderer's duplicate path should
            // surface a pending request.  Only the mock firmware consumes the pipe.
            if(phase==0 && accepted==3) {
                if(write(fds[1],"can\n",4)!=4) abort();
                phase=1; fprintf(stderr,"Mock sent separate can request\n");
            } else if(phase==1) {
                char b[4]; if(read(fds[0],b,4)!=4||memcmp(b,"can\n",4)) abort();
                phase=2; fprintf(stderr,"Mock can accepted\n");
            } else if(phase==2 && accepted>=7) {
                if(write(fds[1],"letgo\n",6)!=6) abort();
                phase=3; fprintf(stderr,"Mock sent separate letgo request\n");
            } else if(phase==3) {
                char b[6]; if(read(fds[0],b,6)!=6||memcmp(b,"letgo\n",6)) abort();
                for(int i=0;i<2;++i)
                    if(!parts[i].let_go(parts[i].ctx,"/tmp",why,sizeof why)) {fprintf(stderr,"Mock release failed: %s\n",why);abort();}
                usleep(100000);
                for(int i=1;i>=0;--i)
                    if(!parts[i].take_back(parts[i].ctx,"/tmp",why,sizeof why)) {fprintf(stderr,"Mock resume failed: %s\n",why);abort();}
                phase=4; fprintf(stderr,"Mock separate letgo, reverse goon and guest clock rebase PASS\n");
            }
        }
    }
    ++swaps; next(w);
}
__attribute__((destructor)) static void done(void) {
    fprintf(stderr,"Mock phase=%u participants=%u swaps=%u ready=%u\n",phase,reg,swaps,accepted);
}
