/* tcpmany: 8 tasks open a connection at the same moment, the first TCP of the boot */
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/socket.h>
#include <dos/dostags.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <string.h>
#include <stdio.h>
#define N 8
struct Library *SocketBase;
static volatile int ready, go, ok, done;
static struct Task *parent;
static void one(void){ struct Library *SocketBase = OpenLibrary("bsdsocket.library", 3); struct sockaddr_in a; socklen_t n = sizeof a; int l, c, s, r = 0;
 if (SocketBase) { memset(&a, 0, sizeof a); a.sin_len = sizeof a; a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); l = socket(AF_INET, SOCK_STREAM, 0); r = bind(l, (void *)&a, sizeof a) == 0 && listen(l, 1) == 0 && getsockname(l, (void *)&a, &n) == 0; c = socket(AF_INET, SOCK_STREAM, 0);
  Forbid(); ready++; Permit(); while (!go) Delay(1);
  r = r && connect(c, (void *)&a, sizeof a) == 0 && (s = accept(l, 0, 0)) >= 0; CloseSocket(s); CloseSocket(c); CloseSocket(l); CloseLibrary(SocketBase); }
 Forbid(); ok += r; done++; Signal(parent, SIGBREAKF_CTRL_F); }
int main(void){ int i; parent = FindTask(NULL); for (i = 0; i < N; i++) CreateNewProcTags(NP_Entry, (IPTR)one, NP_StackSize, 65536, NP_Name, (IPTR)"tcpmany", TAG_DONE); while (ready < N) Delay(1); go = 1; while (done < N) Wait(SIGBREAKF_CTRL_F); printf("%d of %d connected\n", ok, N); return 0; }
