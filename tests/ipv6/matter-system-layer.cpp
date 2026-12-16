#include <system/SystemLayerImplSelect.h>

#include <chrono>
#include <cstdio>
#include <netinet/in.h>
#include <thread>

bool CheckMatterUdpEndpoint(chip::System::LayerImplSelect &layer, const char *interfaceName);

namespace {

using chip::System::Clock::Milliseconds32;
using chip::System::Layer;
using chip::System::LayerImplSelect;
using namespace std::chrono;

void TimerFired(Layer *, void *state)
{
    *static_cast<bool *>(state) = true;
}

void PollOnce(LayerImplSelect &layer)
{
    layer.PrepareEvents();
    layer.WaitForEvents();
    layer.HandleEvents();
}

bool CheckLoop(LayerImplSelect &layer)
{
    bool fired = false;
    if (layer.StartTimer(Milliseconds32(80), TimerFired, &fired) != CHIP_NO_ERROR)
        return false;
    auto started = steady_clock::now();
    PollOnce(layer); // StartTimer can leave a wake notification pending.
    if (!fired)
        PollOnce(layer);
    const auto elapsed = duration_cast<milliseconds>(steady_clock::now() - started);
    if (!fired || elapsed < milliseconds(70))
        return false;
    std::printf("PASS SDK timer callback (%ld ms)\n", static_cast<long>(elapsed.count()));

    fired = false;
    if (layer.StartTimer(Milliseconds32(2000), TimerFired, &fired) != CHIP_NO_ERROR)
        return false;
    started = steady_clock::now();
    std::thread worker([&layer] {
        std::this_thread::sleep_for(milliseconds(40));
        layer.Signal();
    });
    do {
        PollOnce(layer);
    } while (steady_clock::now() - started < milliseconds(30) && !fired && layer.IsSelectResultValid());
    worker.join();
    const auto woken = duration_cast<milliseconds>(steady_clock::now() - started);
    layer.CancelTimer(TimerFired, &fired);
    if (fired || !layer.IsSelectResultValid() || woken < milliseconds(30) || woken >= milliseconds(1000)) {
        std::printf("FAIL SDK notification (%ld ms, timer=%d, valid=%d)\n",
                    static_cast<long>(woken.count()), fired, layer.IsSelectResultValid());
        return false;
    }
    std::printf("PASS SDK cross-task notification (%ld ms)\n", static_cast<long>(woken.count()));
    return true;
}

struct SocketRead {
    matter::aros::SocketContext &sockets;
    int fd;
    bool received = false;
};

void OnReadable(chip::System::SocketEvents events, intptr_t data)
{
    using chip::System::SocketEventFlags;
    if (!events.Has(SocketEventFlags::kRead))
        return;
    auto &state = *reinterpret_cast<SocketRead *>(data);
    char byte = 0;
    iovec vector{&byte, sizeof(byte)};
    msghdr message{};
    message.msg_iov = &vector;
    message.msg_iovlen = 1;
    state.received = state.sockets.Receive(state.fd, message, MSG_DONTWAIT) == 1 && byte == 'M';
}

bool SendToWatchedSocket(LayerImplSelect &layer, SocketRead &state, chip::System::SocketWatchToken &watch)
{
    sockaddr_in6 target{};
    target.sin6_family = AF_INET6;
    target.sin6_addr.s6_addr[15] = 1;
    socklen_t length = sizeof(target);
    auto *address = reinterpret_cast<sockaddr *>(&target);
    if (state.sockets.Bind(state.fd, address, length) < 0 ||
        state.sockets.LocalAddress(state.fd, address, &length) < 0 ||
        layer.StartWatchingSocket(state.fd, &watch) != CHIP_NO_ERROR ||
        layer.SetCallback(watch, OnReadable, reinterpret_cast<intptr_t>(&state)) != CHIP_NO_ERROR ||
        layer.RequestCallbackOnPendingRead(watch) != CHIP_NO_ERROR)
        return false;

    char byte = 'M';
    iovec vector{&byte, sizeof(byte)};
    msghdr message{};
    message.msg_name = &target;
    message.msg_namelen = length;
    message.msg_iov = &vector;
    message.msg_iovlen = 1;
    if (state.sockets.Send(state.fd, message, 0) != 1)
        return false;

    bool expired = false;
    if (layer.StartTimer(Milliseconds32(500), TimerFired, &expired) != CHIP_NO_ERROR)
        return false;
    while (!state.received && !expired && layer.IsSelectResultValid())
        PollOnce(layer);
    layer.CancelTimer(TimerFired, &expired);
    return state.received && !expired;
}

bool CheckSocketWatch(LayerImplSelect &layer)
{
    auto &sockets = layer.GetArosSocketContext();
    SocketRead state{sockets, sockets.Create(AF_INET6, SOCK_DGRAM, 0)};
    if (state.fd < 0)
        return false;
    auto watch = layer.InvalidSocketWatchToken();
    const bool received = SendToWatchedSocket(layer, state, watch);
    const bool stopped = watch == layer.InvalidSocketWatchToken() || layer.StopWatchingSocket(&watch) == CHIP_NO_ERROR;
    const bool closed = sockets.Close(state.fd) == 0;
    if (received && stopped && closed)
        std::puts("PASS SDK UDP readiness callback");
    return received && stopped && closed;
}

} // namespace

int main(int argc, char **argv)
{
    LayerImplSelect layer;
    if (layer.Init() != CHIP_NO_ERROR)
        return 20;
    const bool passed = CheckLoop(layer) && CheckSocketWatch(layer) &&
        CheckMatterUdpEndpoint(layer, argc == 2 ? argv[1] : nullptr);
    layer.Shutdown();
    if (!passed)
        std::puts("FAIL SDK select layer");
    return passed ? 0 : 20;
}
