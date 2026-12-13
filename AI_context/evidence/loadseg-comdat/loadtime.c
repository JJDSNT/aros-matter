/* Time LoadSeg and RunCommand of a program: loadtime PROGRAM ARGUMENTS... */
#include <proto/dos.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
int main(int argc, char **argv)
{
    char line[512] = "";
    for (int i = 2; i < argc; ++i) { strcat(line, argv[i]); strcat(line, " "); }
    strcat(line, "\n");
    double a = now();
    BPTR seg = LoadSeg((CONST_STRPTR)argv[1]);
    double b = now();
    if (!seg) return 20;
    LONG rc = RunCommand(seg, 262144, (STRPTR)line, strlen(line));
    double c = now();
    UnLoadSeg(seg);
    printf("program=%s loadseg=%.3f run=%.3f rc=%ld\n", argv[1], b - a, c - b, (long)rc);
    return 0;
}
