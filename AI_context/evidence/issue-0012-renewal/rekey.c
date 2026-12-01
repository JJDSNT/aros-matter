/* rekey client HOST PORT N MASK: N connections from one local port to a server that closes first, the keys
 *   asked for anew (MASK) before each but the first: ms each takes to connect
 * rekey hold HOST PORT N MASK: one connection, N echoes, the keys anew between
 * rekey loop MS MASK SECONDS: asks every MS */
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/socket.h>
#include <exec/memory.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <errno.h>
struct Library *SocketBase;
static void ask(int m){ struct MsgPort *p; Forbid(); p = FindPort("REKEY"); if (!p) { p = AllocMem(sizeof(*p) + 8, MEMF_PUBLIC | MEMF_CLEAR); strcpy((char *)(p + 1), "REKEY"); p->mp_Node.ln_Name = (char *)(p + 1); p->mp_Flags = PA_IGNORE; NEWLIST(&p->mp_MsgList); p->mp_Node.ln_Pri = 0; AddPort(p); } p->mp_Node.ln_Pri = m; Permit(); }
static long ms(void){ struct DateStamp d; DateStamp(&d); return d.ds_Minute * 60000 + d.ds_Tick * 20; }
static int conn(struct sockaddr_in *to, int lport){ struct sockaddr_in a; int s = socket(AF_INET, SOCK_STREAM, 0), on = 1; memset(&a, 0, sizeof a); a.sin_len = sizeof a; a.sin_family = AF_INET; a.sin_port = htons(lport); setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &on, sizeof on); if (lport && bind(s, (void *)&a, sizeof a)) { CloseSocket(s); return -2; } if (connect(s, (void *)to, sizeof *to)) { CloseSocket(s); return -1; } return s; }
int main(int c, char **v){ struct sockaddr_in to; int i, n, m; SocketBase = OpenLibrary("bsdsocket.library", 4); setvbuf(stdout, NULL, _IONBF, 0);
 if (!strcmp(v[1], "loop")) { long e = ms() + atol(v[4]) * 1000; while (ms() < e) { ask(atoi(v[3])); Delay(atoi(v[2]) / 20); } return 0; }
 memset(&to, 0, sizeof to); to.sin_len = sizeof to; to.sin_family = AF_INET; to.sin_port = htons(atoi(v[3])); to.sin_addr.s_addr = inet_addr(v[2]); n = atoi(v[4]); m = atoi(v[5]);
 if (!strcmp(v[1], "client")) { for (i = 0; i < n; i++) { long t; int s; char b[16]; if (i && m) ask(m); t = ms(); s = conn(&to, 40000); printf("%d: %s %ld ms\n", i, s >= 0 ? "connected" : s == -2 ? "bind" : "failed", ms() - t); if (s >= 0) { while (recv(s, b, 16, 0) > 0) ; CloseSocket(s); } Delay(10); } }
 else { int s = conn(&to, 0), ok = 0; for (i = 0; i < n; i++) { char b[16]; if (m) { int x; ask(m); x = conn(&to, 0); if (x >= 0) CloseSocket(x); } if (send(s, "hello", 5, 0) == 5 && recv(s, b, 5, 0) > 0) ok++; Delay(10); } printf("%d of %d echoes\n", ok, n); CloseSocket(s); }
 CloseLibrary(SocketBase); return 0; }
