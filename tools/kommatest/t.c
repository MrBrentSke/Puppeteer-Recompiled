#include "spu_context.h"
#include <stdio.h>
#include <immintrin.h>
#define ALL(X) X(fa,2) X(fs,2) X(fm,2) X(fma,3) X(fms,3) X(fnms,3) X(fcgt,2) X(fceq,2) X(fcmgt,2) X(fcmeq,2) X(fi,2) X(frest,1) X(frsqest,1) X(cflts0,1) X(cflts1,1) X(cflts2,1) X(cfltu0,1) X(cfltu1,1) X(cfltu2,1) X(csflt0,1) X(csflt1,1) X(csflt2,1) X(cuflt0,1) X(cuflt1,1) X(cuflt2,1) X(fesd,1) X(frds,1) X(dfa,2) X(dfs,2) X(dfm,2)
#define D(n,k) u128 E_##n(); u128 R_##n();
ALL(D)
static uint64_t S=88172645463325252ull; static uint32_t rnd(void){S^=S<<13;S^=S>>7;S^=S<<17;return S>>20;}
static uint32_t val(void){uint32_t r=rnd(); switch(rnd()&15){case 0:return r&0x80000000u;case 1:return (r&0x807FFFFF);case 2:return r|0x7F800000;case 3:return (r&0x80FFFFFF)|0x7F000000;case 4:return (r&0x80FFFFFF);case 5:case 6:return r; case 7: return (r&0x80000000)|0x3F800000|(rnd()&3);default:return (r&0x80000000u)|((110+(rnd()%34))<<23)|(r&0x7FFFFF);}}
int main(int c,char**v){ long N=atol(v[1]); const unsigned nm=_mm_getcsr();
 int k=0;
#define X(n,k) {long bad=0; for(long i=0;i<N;i++){u128 a,b,d; for(int j=0;j<4;j++){a._u32[j]=val();b._u32[j]=val();d._u32[j]=val(); if((rnd()&7)==0) d._u32[j]=a._u32[j]^(rnd()&1?0x80000000u:0)^(rnd()&1); if((rnd()&7)==0) b._u32[j]=a._u32[j]^(rnd()&1?0x80000000u:0)^(rnd()&3);} \
  u128 e=k==1?E_##n(a):k==2?E_##n(a,b):E_##n(a,b,d); _mm_setcsr(0xFFC0); u128 r=k==1?R_##n(a):k==2?R_##n(a,b):R_##n(a,b,d); _mm_setcsr(nm); \
  if(memcmp(&e,&r,16)){ if(bad++<3) for(int j=0;j<4;j++) if(e._u32[j]!=r._u32[j]) printf("  " #n " a=%08X b=%08X c=%08X exact=%08X rz=%08X\n",a._u32[j],b._u32[j],d._u32[j],e._u32[j],r._u32[j]);} } printf("%-8s fout %ld van %ld\n",#n,bad,N);}
 ALL(X) return 0;}
