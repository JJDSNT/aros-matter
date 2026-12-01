/* drawmany: 8 tasks, 25 s: sockets bound to ephemeral ports (4 bytes a draw) and datagrams (an IP ID each) */
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/socket.h>
#include <dos/dostags.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <string.h>
#include <stdio.h>
static volatile int done, n; static struct Task *parent;
static void one(void){ struct Library *SocketBase = OpenLibrary("bsdsocket.library", 3); struct sockaddr_in a; struct DateStamp t0, t; int k = 0; DateStamp(&t0);
 if (SocketBase) do { int s = socket(AF_INET, SOCK_DGRAM, 0); memset(&a, 0, sizeof a); a.sin_len = sizeof a; a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); a.sin_port = htons(9); sendto(s, "x", 1, 0, (void *)&a, sizeof a); CloseSocket(s); k++; DateStamp(&t); } while ((t.ds_Minute - t0.ds_Minute) * 3000 + t.ds_Tick - t0.ds_Tick < 1250);
 if (SocketBase) CloseLibrary(SocketBase); Forbid(); n += k; done++; Signal(parent, SIGBREAKF_CTRL_F); }
int main(void){ int i; parent = FindTask(NULL); for (i = 0; i < 8; i++) CreateNewProcTags(NP_Entry, (IPTR)one, NP_StackSize, 65536, TAG_DONE); while (done < 8) Wait(SIGBREAKF_CTRL_F); printf("%d datagrams in 25 s\n", n); return 0; }
