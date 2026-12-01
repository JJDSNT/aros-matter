#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
int main(void){ unsigned char a[16],b[16]; int i; arc4random_buf(a,16); arc4random_buf(b,16);
 printf("arc4random_buf differ %d\n",memcmp(a,b,16)!=0); errno=0; memset(b,0,16); i=getentropy(b,16); printf("getentropy %d errno %d (EIO %d)\n",i,errno,EIO); return 0;}
