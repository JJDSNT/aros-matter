#include CORE
#include <stdio.h>
#include <string.h>
#include <proto/dos.h>
#include <proto/exec.h>
static struct EntropyBase e;
int main(void){ UBYTE s[56]; struct DateStamp a,b; LONG i,t; memset(s,7,56); DateStamp(&a);
 for(i=0;i<2000;i++) Entropy_CRNG_Reseed(&e,s,56);
 DateStamp(&b); t=(b.ds_Minute-a.ds_Minute)*3000+b.ds_Tick-a.ds_Tick; printf("2000 reseeds of 56 bytes: %ld ms\n",(long)t*20);
 DateStamp(&a); for(i=0;i<2000;i++) Entropy_CRNG_Generate(&e,s,32);
 DateStamp(&b); t=(b.ds_Minute-a.ds_Minute)*3000+b.ds_Tick-a.ds_Tick; printf("2000 generates of 32 bytes: %ld ms\n",(long)t*20); return 0; }
