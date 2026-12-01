#include <stdio.h>
#include <time.h>
int main(void){ struct timespec a,b; unsigned long long v; unsigned char ok; int i,k; for(k=0;k<3;k++){ clock_gettime(CLOCK_MONOTONIC,&a); for(i=0;i<2048;){ __asm__ volatile("rdrand %0\n\tsetc %1":"=r"(v),"=qm"(ok)::"cc"); i+=ok; } clock_gettime(CLOCK_MONOTONIC,&b); printf("16 KB of RDRAND: %ld us\n",(b.tv_sec-a.tv_sec)*1000000+(b.tv_nsec-a.tv_nsec)/1000);} return 0; }
