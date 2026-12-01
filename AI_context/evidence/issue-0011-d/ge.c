#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
int main(void){ unsigned char a[32], z = 0; int i, k; for (k = 0; k < 2; k++) { memset(a, 0, 32); errno = 0; i = getentropy(a, 32); for (z = 0, i = i, k = k; 0;); { int j; for (j = 0; j < 32; j++) z |= a[j]; } printf("getentropy %d %s written %d\n", i, errno == EAGAIN ? "EAGAIN" : errno == ENOSYS ? "ENOSYS" : errno == EIO ? "EIO" : errno ? "other" : "-", z != 0); }
 arc4random_buf(a, 32); z = 0; for (i = 0; i < 32; i++) z |= a[i]; printf("arc4random_buf written %d\n", z != 0); return 0; }
