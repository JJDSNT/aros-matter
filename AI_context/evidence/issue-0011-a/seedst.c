#include <exec/types.h>
#include "entropy_intern.h"
#include <proto/exec.h>
#include <proto/entropy.h>
#include <stdio.h>
#include <string.h>
struct Library *EntropyBase;
int main(void){ struct EntropyBase *e=(void*)(EntropyBase=OpenResource(ENTROPYNAME)); UBYTE k[32],b[32]; struct DateStamp{LONG d,m,t;}; int i;
 if(!e){puts("none");return 5;} printf("flags %lu seeded %d bits %lu credit %lu gather %p\n",(unsigned long)GetEntropyInfo(),e->eb_Seeded,(unsigned long)e->eb_Bits,(unsigned long)e->eb_HWBits,e->eb_HWGather);
 if(e->eb_HWGather){UBYTE h[64],z=0;ULONG n=e->eb_HWGather(e,h,64);for(i=0;i<64;i++)z|=h[i];printf("gather %lu nonzero %d\n",(unsigned long)n,z!=0);} return 0;}
