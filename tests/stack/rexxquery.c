/* rexxquery WHAT... - what AROSTCP's ARexx port answers "QUERY WHAT" with (a RexxMsg: RexxMast is not needed). */
#include <exec/types.h>
#include <exec/ports.h>
#include <rexx/storage.h>
#include <proto/exec.h>
#include <proto/rexxsyslib.h>
#include <stdio.h>
#include <string.h>
struct RxsLib *RexxSysBase;
int main(int argc, char **argv)
{
    struct MsgPort *reply = CreateMsgPort(), *port;
    char cmd[200];
    int i;

    RexxSysBase = (struct RxsLib *)OpenLibrary("rexxsyslib.library", 0);
    if (RexxSysBase == NULL || reply == NULL)
        return 20;
    for (i = 1; i < argc; i++) {
        struct RexxMsg *rm = CreateRexxMsg(reply, NULL, NULL);
        snprintf(cmd, sizeof(cmd), "QUERY %s", argv[i]);
        rm->rm_Args[0] = (IPTR)CreateArgstring(cmd, strlen(cmd));
        rm->rm_Action = RXCOMM | RXFF_RESULT;
        Forbid();
        if ((port = FindPort((STRPTR)"AROSTCP")) != NULL)
            PutMsg(port, &rm->rm_Node);
        Permit();
        if (port == NULL) { printf("no AROSTCP port\n"); return 10; }
        WaitPort(reply); GetMsg(reply);
        printf("%s: rc %ld %s\n", argv[i], (long)rm->rm_Result1, rm->rm_Result1 == 0 && rm->rm_Result2 ? (char *)rm->rm_Result2 : "");
        DeleteRexxMsg(rm);
    }
    return 0;
}
