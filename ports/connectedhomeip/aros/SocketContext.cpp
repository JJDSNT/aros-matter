#include "SocketContext.h"

#include <bsdsocket/socketbasetags.h>
#include <cerrno>
#include <cstring>
#include <memory>
#include <net/if.h>
#include <new>
// AROSTCP exposes the address conversion vectors through its Roadshow ABI.
#define __CONFIG_ROADSHOW__
#include <proto/bsdsocket.h>
#undef __CONFIG_ROADSHOW__
#include <proto/exec.h>
#include <sys/ioctl.h>

namespace matter::aros {
namespace {

struct NativeMessage {
    msghdr header;
    iovec inlineVectors[2];
    std::unique_ptr<iovec[]> allocatedVectors;

    bool Prepare(const msghdr &message)
    {
        header = message;
        if (message.msg_iovlen == 0)
            return true;
        if (message.msg_iovlen < 0 || message.msg_iov == nullptr) {
            errno = EINVAL;
            return false;
        }

        // AROSTCP advances the vectors while transferring data.
        if (message.msg_iovlen <= 2) {
            header.msg_iov = inlineVectors;
        } else {
            allocatedVectors.reset(new (std::nothrow) iovec[message.msg_iovlen]);
            if (!allocatedVectors) {
                errno = ENOMEM;
                return false;
            }
            header.msg_iov = allocatedVectors.get();
        }
        std::memcpy(header.msg_iov, message.msg_iov, message.msg_iovlen * sizeof(iovec));
        return true;
    }
};

bool CopyAddress(sockaddr_storage &storage, const sockaddr *address, socklen_t size)
{
    if (address == nullptr || size < sizeof(sockaddr) || size > sizeof(storage)) {
        errno = EINVAL;
        return false;
    }
    std::memcpy(&storage, address, size);
    // AROS uses the BSD sockaddr layout, including its leading length byte.
    reinterpret_cast<sockaddr *>(&storage)->sa_len = size;
    return true;
}

} // namespace

SocketContext::~SocketContext()
{
    Reset();
}

bool SocketContext::Open()
{
    if (mBase != nullptr)
        return true;
    Library *SocketBase = OpenLibrary(reinterpret_cast<CONST_STRPTR>("bsdsocket.library"), 4);
    if (SocketBase == nullptr)
        return false;
    if (SocketBaseTags(SBTM_SETVAL(SBTC_ERRNOPTR(sizeof(errno))), reinterpret_cast<IPTR>(&errno), TAG_END) != 0) {
        CloseLibrary(SocketBase);
        return false;
    }
    mBase = SocketBase;
    return true;
}

void SocketContext::Reset()
{
    if (mBase != nullptr) {
        CloseLibrary(mBase);
        mBase = nullptr;
    }
}

int SocketContext::Create(int family, int type, int protocol) const
{
    return __socket_WB(mBase, family, type, protocol);
}

int SocketContext::Close(int fd) const
{
    return __CloseSocket_WB(mBase, fd);
}

int SocketContext::Bind(int fd, const sockaddr *address, socklen_t size) const
{
    sockaddr_storage storage{};
    if (!CopyAddress(storage, address, size))
        return -1;
    return __bind_WB(mBase, fd, reinterpret_cast<sockaddr *>(&storage), size);
}

int SocketContext::LocalAddress(int fd, sockaddr *address, socklen_t *size) const
{
    return __getsockname_WB(mBase, fd, address, size);
}

int SocketContext::SetOption(int fd, int level, int option, const void *value, socklen_t size) const
{
    return __setsockopt_WB(mBase, fd, level, option, value, size);
}

int SocketContext::Control(int fd, unsigned long request, void *argument) const
{
    return __IoctlSocket_WB(mBase, fd, request, static_cast<char *>(argument));
}

const char *SocketContext::FormatAddress(int family, const void *address, char *text, socklen_t size) const
{
    return __inet_ntop_WB(mBase, family, const_cast<void *>(address), text, size);
}

int SocketContext::ParseAddress(int family, const char *text, void *address) const
{
    return __inet_pton_WB(mBase, family, text, address);
}

int SocketContext::Send(int fd, const msghdr &message, int flags) const
{
    NativeMessage native;
    if (!native.Prepare(message))
        return -1;
    sockaddr_storage storage{};
    if (message.msg_name != nullptr) {
        if (!CopyAddress(storage, static_cast<const sockaddr *>(message.msg_name), message.msg_namelen))
            return -1;
        native.header.msg_name = &storage;
    }
    return __sendmsg_WB(mBase, fd, &native.header, flags);
}

int SocketContext::Receive(int fd, msghdr &message, int flags) const
{
    NativeMessage native;
    if (!native.Prepare(message))
        return -1;
    const int result = __recvmsg_WB(mBase, fd, &native.header, flags);
    if (result >= 0) {
        message.msg_namelen = native.header.msg_namelen;
        message.msg_controllen = native.header.msg_controllen;
        message.msg_flags = native.header.msg_flags;
    }
    return result;
}

int SocketContext::WaitForSockets(int count, fd_set *read, fd_set *write, fd_set *error, timeval *timeout,
                                  ULONG *signalMask) const
{
    return __WaitSelect_WB(mBase, count, read, write, error, timeout, signalMask);
}

} // namespace matter::aros
