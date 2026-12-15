#ifndef MATTER_AROS_TASK_WAKEUP_H
#define MATTER_AROS_TASK_WAKEUP_H

#include <exec/types.h>
#include <mutex>

struct Task;

namespace matter::aros {

// Open, read the mask, and close on the controller task. Other tasks may
// notify it while it is open. Join those tasks before destroying the object.
class TaskWakeup
{
public:
    ~TaskWakeup();
    bool Open();
    void Close();
    bool Notify();
    ULONG Mask() const;

private:
    std::mutex mLock;
    Task *mOwner = nullptr;
    LONG mBit = -1;
};

} // namespace matter::aros

#endif
