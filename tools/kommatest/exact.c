#include "spu_context.h"
#include "spu_helpers.h"
#define T1(n) u128 N(n)(u128 a){return spu_##n(a);}
#define T2(n) u128 N(n)(u128 a,u128 b){return spu_##n(a,b);}
#define T3(n) u128 N(n)(u128 a,u128 b,u128 c){return spu_##n(a,b,c);}
#define TI(n) u128 N(n##0)(u128 a){return spu_##n(a,173);} u128 N(n##1)(u128 a){return spu_##n(a,155);} u128 N(n##2)(u128 a){return spu_##n(a,140);}
T2(fa) T2(fs) T2(fm) T3(fma) T3(fms) T3(fnms) T2(fcgt) T2(fceq) T2(fcmgt) T2(fcmeq) T2(fi) T1(frest) T1(frsqest) TI(cflts) TI(cfltu) TI(csflt) TI(cuflt)
T1(fesd) T1(frds) T2(dfa) T2(dfs) T2(dfm)
