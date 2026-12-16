#include "TaskWorkQueue.h"
#include "TaskWakeup.h"

#include <new>
#include <system_error>

namespace matter::aros {

TaskWorkQueue::~TaskWorkQueue()
{
    Close();
}

CHIP_ERROR TaskWorkQueue::Open(TaskWakeup &wakeup)
{
    std::lock_guard<std::mutex> lock(mLock);
    if (mWakeup != nullptr || wakeup.Mask() == 0)
        return CHIP_ERROR_INCORRECT_STATE;
    mClosing = false;
    try {
        mWorker = std::thread(&TaskWorkQueue::WorkLoop, this);
    } catch (const std::bad_alloc &) {
        return CHIP_ERROR_NO_MEMORY;
    } catch (const std::system_error &) {
        return CHIP_ERROR_INTERNAL;
    }
    mWakeup = &wakeup;
    return CHIP_NO_ERROR;
}

void TaskWorkQueue::Close()
{
    {
        std::lock_guard<std::mutex> lock(mLock);
        if (mWakeup == nullptr)
            return;
        mClosing = true;
    }
    mReady.notify_one();
    mWorker.join();
    {
        std::lock_guard<std::mutex> lock(mLock);
        mWakeup = nullptr;
    }
    DrainForeground();
}

CHIP_ERROR TaskWorkQueue::ScheduleBackgroundWork(Callback callback, intptr_t argument)
{
    if (callback == nullptr)
        return CHIP_ERROR_INVALID_ARGUMENT;
    {
        std::lock_guard<std::mutex> lock(mLock);
        if (mWakeup == nullptr || mClosing)
            return CHIP_ERROR_INCORRECT_STATE;
        try {
            mBackground.push_back({callback, argument});
        } catch (const std::bad_alloc &) {
            return CHIP_ERROR_NO_MEMORY;
        }
    }
    mReady.notify_one();
    return CHIP_NO_ERROR;
}

CHIP_ERROR TaskWorkQueue::ScheduleWork(Callback callback, intptr_t argument)
{
    if (callback == nullptr)
        return CHIP_ERROR_INVALID_ARGUMENT;
    std::lock_guard<std::mutex> lock(mLock);
    if (mWakeup == nullptr)
        return CHIP_ERROR_INCORRECT_STATE;
    try {
        mForeground.push_back({callback, argument});
    } catch (const std::bad_alloc &) {
        return CHIP_ERROR_NO_MEMORY;
    }
    mWakeup->Notify();
    return CHIP_NO_ERROR;
}

void TaskWorkQueue::DrainForeground()
{
    std::list<Work> ready;
    {
        std::lock_guard<std::mutex> lock(mLock);
        ready.splice(ready.end(), mForeground);
    }
    for (const Work &work : ready)
        work.callback(work.argument);
}

void TaskWorkQueue::WorkLoop()
{
    for (;;) {
        std::unique_lock<std::mutex> lock(mLock);
        mReady.wait(lock, [this] { return mClosing || !mBackground.empty(); });
        if (mBackground.empty())
            return;
        const Work work = mBackground.front();
        mBackground.pop_front();
        lock.unlock();
        work.callback(work.argument);
    }
}

} // namespace matter::aros
