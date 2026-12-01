#include <proto/exec.h>
#include <proto/socket.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <string.h>
#include <stdio.h>
struct Library *SocketBase;
int main(void){ struct sockaddr_in a; socklen_t n = sizeof a; int l, c, s; SocketBase = OpenLibrary("bsdsocket.library", 3); if (!SocketBase) return 20; memset(&a, 0, sizeof a); a.sin_len = sizeof a; a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); l = socket(AF_INET, SOCK_STREAM, 0); bind(l, (void *)&a, sizeof a); listen(l, 1); getsockname(l, (void *)&a, &n); c = socket(AF_INET, SOCK_STREAM, 0); printf("connect %d\n", connect(c, (void *)&a, sizeof a)); s = accept(l, 0, 0); CloseSocket(s); CloseSocket(c); CloseSocket(l); CloseLibrary(SocketBase); return 0; }
