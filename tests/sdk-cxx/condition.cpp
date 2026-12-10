#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <new>
#include <thread>
#include <pthread.h>

static int constructor()
{
    // Back the current object with extra aligned storage to measure the old
    // constructor without letting its stores reach an unrelated object.
    alignas(128) static unsigned char storage[1024];
    std::memset(storage, 0xa5, sizeof(storage));
    auto *cv = ::new (static_cast<void*>(storage)) std::condition_variable;
    const volatile unsigned char *bytes = storage;
    size_t written = sizeof(storage);
    while (written && bytes[written - 1] == 0xa5)
        --written;
    std::printf("pthread_cond=%zu cpp_cond=%zu cpp_align=%zu constructor_extent=%zu\n",
                sizeof(pthread_cond_t), sizeof(*cv), alignof(std::condition_variable), written);
    if (written > sizeof(*cv))
        return 1;
    cv->~condition_variable();
    std::puts("constructor bounds passed");
    return 0;
}

static int threads()
{
    {
        std::mutex mutex;
        std::condition_variable cv;
        bool ready = false;
        std::thread worker([&] {
            std::lock_guard<std::mutex> lock(mutex);
            ready = true;
            cv.notify_one();
        });
        {
            std::unique_lock<std::mutex> lock(mutex);
            cv.wait(lock, [&] { return ready; });
        }
        worker.join();
        std::puts("joined");
        std::fflush(stdout);
    }
    std::puts("destruction passed");
    return 0;
}

int main(int argc, char** argv)
{
    if (argc != 2)
        return 2;
    if (std::strcmp(argv[1], "constructor") == 0)
        return constructor();
    if (std::strcmp(argv[1], "threads") == 0)
        return threads();
    if (std::strcmp(argv[1], "pthread") == 0) {
        pthread_cond_t cv;
        if (pthread_cond_init(&cv, nullptr) != 0 || pthread_cond_destroy(&cv) != 0)
            return 1;
        std::puts("pthread init/destroy passed");
        return 0;
    }
    return 2;
}
