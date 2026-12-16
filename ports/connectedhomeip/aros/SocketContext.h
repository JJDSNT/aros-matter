#ifndef MATTER_AROS_SOCKET_CONTEXT_H
#define MATTER_AROS_SOCKET_CONTEXT_H

#include <exec/types.h>
#include <sys/socket.h>
#include <sys/time.h>

struct Library;

namespace matter::aros {

// Create and use this context in the task that runs the controller's event loop.
// Close all its sockets before destroying the context.
class SocketContext
{
public:
    SocketContext() = default;
    ~SocketContext();
    SocketContext(const SocketContext &) = delete;
    SocketContext &operator=(const SocketContext &) = delete;

    bool Open();
    void Reset();
    int Create(int family, int type, int protocol) const;
    int Close(int fd) const;
    int Bind(int fd, const sockaddr *address, socklen_t size) const;
    int LocalAddress(int fd, sockaddr *address, socklen_t *size) const;
    int SetOption(int fd, int level, int option, const void *value, socklen_t size) const;
    int Control(int fd, unsigned long request, void *argument) const;
    const char *FormatAddress(int family, const void *address, char *text, socklen_t size) const;
    int ParseAddress(int family, const char *text, void *address) const;
    int Send(int fd, const msghdr &message, int flags) const;
    int Receive(int fd, msghdr &message, int flags) const;
    int WaitForSockets(int count, fd_set *read, fd_set *write, fd_set *error, timeval *timeout,
                       ULONG *signalMask = nullptr) const;

private:
    Library *mBase = nullptr;
};

} // namespace matter::aros

#endif
