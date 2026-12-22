#include <exec/libraries.h>
#include <midi/camd.h>
#include <midi/camdendpoint.h>
#include <proto/camd.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <utility/tagitem.h>
#include <stdio.h>

struct Library *CamdBase;

int main(void)
{
    APTR watch;
    BYTE signal;
    ULONG start, count = 0;
    struct CAMDHandleV1 snapshot = {0};
    struct CAMDGenerationV1 generation = {0};
    LONG status;
    int failures = 0;

    CamdBase = OpenLibrary("camd.library", 42);
    if (!CamdBase) {
        puts("FAIL opening camd.library 42");
        return 1;
    }
    printf("camd.library %u.%u\n", CamdBase->lib_Version, CamdBase->lib_Revision);
    failures += CamdBase->lib_Version != 42 || CamdBase->lib_Revision != 0;
    start = CamdTime();
    Delay(2);
    if (CamdTime() == start) {
        puts("FAIL CamdTime did not advance");
        ++failures;
    }
    signal = AllocSignal(-1);
    if (signal < 0) {
        CloseLibrary(CamdBase);
        return 1;
    }
    struct TagItem watch_tags[] = {{CWA_SigBit, (IPTR)signal}, {TAG_DONE, 0}};
    watch = StartClusterWatchA(watch_tags);
    if (watch)
        EndClusterWatch(watch);
    else {
        puts("FAIL StartClusterWatchA");
        ++failures;
    }
    FreeSignal(signal);
    status = ObtainEndpointSnapshot(&snapshot, &count, &generation);
    if (status == 0)
        ReleaseEndpointSnapshot(&snapshot);
    else {
        printf("FAIL ObtainEndpointSnapshot %ld\n", (long)status);
        ++failures;
    }
    CloseLibrary(CamdBase);
    printf("camdversion: %d failure(s)\n", failures);
    return failures ? 1 : 0;
}
