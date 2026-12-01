#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
int main(void){ const char *p[] = {"/dev/urandom","/dev/random","/dev/hwrng","/dev/srandom"}; int i; for (i = 0; i < 4; i++) { int f = open(p[i], O_RDONLY); char b[8]; printf("%s: fd %d errno %d", p[i], f, f < 0 ? errno : 0); if (f >= 0) { printf(" read %d", (int)read(f, b, 8)); close(f); } printf("\n"); fflush(stdout); } return 0; }
