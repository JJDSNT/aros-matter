#ifndef MATTER_AROS_TASK_WORK_QUEUE_H
#define MATTER_AROS_TASK_WORK_QUEUE_H

#include <condition_variable>
#include <cstdint>
#include <lib/core/CHIPError.h>
#include <list>
#include <mutex>
#include <thread>

namespace matter::aros {

class TaskWakeup;

// The SDK owner task opens, drains and closes this queue. Workers post through
// the synchronized methods. Close drains accepted work and joins the worker
// before the owner tears down its wakeup and socket context.
class TaskWorkQueue
{
public:
    using Callback = void (*)(intptr_t);

    ~TaskWorkQueue();
    CHIP_ERROR Open(TaskWakeup &wakeup);
    void Close();
    CHIP_ERROR ScheduleBackgroundWork(Callback callback, intptr_t argument);
    CHIP_ERROR ScheduleWork(Callback callback, intptr_t argument);
    void DrainForeground();

private:
    struct Work {
        Callback callback;
        intptr_t argument;
    };

    void WorkLoop();

    std::mutex mLock;
    std::condition_variable mReady;
    std::list<Work> mBackground;
    std::list<Work> mForeground;
    TaskWakeup *mWakeup = nullptr;
    bool mClosing = false;
    std::thread mWorker;
};

} // namespace matter::aros

#endif
