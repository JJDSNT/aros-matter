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

struct WorkProbe {
    matter::aros::TaskWorkQueue &queue;
    std::thread::id owner = std::this_thread::get_id();
    bool ranOnWorker = false;
    bool completedOnOwner = false;
    bool lambdaOnOwner = false;
};

void CompleteWork(intptr_t data)
{
    auto &probe = *reinterpret_cast<WorkProbe *>(data);
    probe.completedOnOwner = probe.ranOnWorker && std::this_thread::get_id() == probe.owner;
}

void BackgroundWork(intptr_t data)
{
    auto &probe = *reinterpret_cast<WorkProbe *>(data);
    probe.ranOnWorker = std::this_thread::get_id() != probe.owner;
    if (probe.queue.ScheduleWork(CompleteWork, data) != CHIP_NO_ERROR)
        std::puts("FAIL scheduling owner-task continuation");
}

bool CheckWorkQueue(LayerImplSelect &layer, WorkProbe &probe)
{
    bool expired = false;
    if (layer.StartTimer(Milliseconds32(1000), TimerFired, &expired) != CHIP_NO_ERROR)
        return false;
    const CHIP_ERROR lambdaScheduled = layer.ScheduleLambda([&] {
        probe.lambdaOnOwner = std::this_thread::get_id() == probe.owner;
    });
    const CHIP_ERROR scheduled = probe.queue.ScheduleBackgroundWork(BackgroundWork, reinterpret_cast<intptr_t>(&probe));
    if (scheduled == CHIP_NO_ERROR && lambdaScheduled == CHIP_NO_ERROR) {
        do {
            PollOnce(layer);
        } while ((!probe.completedOnOwner || !probe.lambdaOnOwner) && !expired && layer.IsSelectResultValid());
    }
    layer.CancelTimer(TimerFired, &expired);
    if (!probe.completedOnOwner || !probe.lambdaOnOwner || expired)
        return false;
    std::puts("PASS SDK lambda executed on the owner task");
    std::puts("PASS SDK background work returned to the owner task");
    return true;
}

} // namespace

int main(int argc, char **argv)
{
    LayerImplSelect layer;
    if (layer.Init() != CHIP_NO_ERROR)
        return 20;
    WorkProbe probe{layer.GetArosWorkQueue()};
    WorkProbe shutdownProbe{layer.GetArosWorkQueue()};
    const bool passed = CheckLoop(layer) && CheckSocketWatch(layer) &&
        CheckMatterUdpEndpoint(layer, argc == 2 ? argv[1] : nullptr) && CheckWorkQueue(layer, probe);
    const CHIP_ERROR scheduled = passed
        ? shutdownProbe.queue.ScheduleBackgroundWork(BackgroundWork, reinterpret_cast<intptr_t>(&shutdownProbe))
        : CHIP_ERROR_INCORRECT_STATE;
    layer.Shutdown();
    const bool drained = scheduled == CHIP_NO_ERROR && shutdownProbe.completedOnOwner &&
        shutdownProbe.queue.ScheduleWork(CompleteWork, reinterpret_cast<intptr_t>(&shutdownProbe)) ==
            CHIP_ERROR_INCORRECT_STATE;
    if (passed && drained)
        std::puts("PASS SDK work queue drained on shutdown");
    else
        std::puts("FAIL SDK select layer");
    return passed && drained ? 0 : 20;
}
