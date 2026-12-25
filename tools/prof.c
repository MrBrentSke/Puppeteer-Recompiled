#define _GNU_SOURCE
#include <signal.h>
#include <sys/time.h>
#include <sys/syscall.h>
#include <ucontext.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <pthread.h>
#include <stdint.h>
#include <execinfo.h>
#define N (1<<21)
typedef struct{void*bt[6];int tid;}S; static S*s; static volatile unsigned n; static volatile int on;
static void h(int g,siginfo_t*i,void*u){ if(!on)return; int e=errno; void*b[9]; int k=backtrace(b,9); unsigned x=__atomic_fetch_add(&n,1,__ATOMIC_RELAXED); if(x<N){ S*q=&s[x]; q->tid=syscall(SYS_gettid); q->bt[0]=(void*)((ucontext_t*)u)->uc_mcontext.gregs[REG_RIP]; for(int j=3;j<8&&j<k;j++)q->bt[j-2]=b[j]; } errno=e; }
static void*dr(void*x){ sigset_t m; sigfillset(&m); pthread_sigmask(SIG_BLOCK,&m,0); for(;;){ usleep(300000); if(access("/tmp/profgo",F_OK))continue; int sec=20; FILE*g=fopen("/tmp/profgo","r"); fscanf(g,"%d",&sec); fclose(g); unlink("/tmp/profgo"); n=0; memset(s,0,N*sizeof(S)); on=1;
 struct itimerval t={{0,2000},{0,2000}}; setitimer(ITIMER_PROF,&t,0); sleep(sec); on=0; struct itimerval z={{0,0},{0,0}}; setitimer(ITIMER_PROF,&z,0);
 FILE*o=fopen("/tmp/prof.txt","w"); for(unsigned i=0;i<n&&i<N;i++){fprintf(o,"%d",s[i].tid); for(int j=0;j<6;j++)fprintf(o," %p",s[i].bt[j]); fputc('\n',o);} fclose(o);
 char b[4096];size_t r; o=fopen("/tmp/profmaps.tmp","w");g=fopen("/proc/self/maps","r"); while((r=fread(b,1,4096,g))>0)fwrite(b,1,r,o); fclose(o);fclose(g); system("for t in /proc/$PPID/task/*; do echo $(basename $t) $(tr ' ' _ < $t/comm); done > /tmp/profthr"); rename("/tmp/profmaps.tmp","/tmp/profmaps"); } }
__attribute__((constructor))static void init(void){ if(!strstr(program_invocation_short_name,"MyGame"))return; void*b[4]; backtrace(b,4); s=malloc(N*sizeof(S)); struct sigaction a; memset(&a,0,sizeof a); a.sa_sigaction=h; a.sa_flags=SA_SIGINFO|SA_RESTART; sigaction(SIGPROF,&a,0); pthread_t t; pthread_create(&t,0,dr,0);}
