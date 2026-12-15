#include "TaskWakeup.h"

#include <proto/exec.h>

namespace matter::aros {

TaskWakeup::~TaskWakeup()
{
    Close();
}

bool TaskWakeup::Open()
{
    std::lock_guard<std::mutex> lock(mLock);
    if (mOwner != nullptr)
        return mOwner == FindTask(nullptr);
    const LONG bit = AllocSignal(-1);
    if (bit < 0)
        return false;
    mBit = bit;
    mOwner = FindTask(nullptr);
    return true;
}

void TaskWakeup::Close()
{
    std::lock_guard<std::mutex> lock(mLock);
    if (mOwner == nullptr)
        return;
    SetSignal(0, Mask());
    FreeSignal(mBit);
    mOwner = nullptr;
    mBit = -1;
}

bool TaskWakeup::Notify()
{
    std::lock_guard<std::mutex> lock(mLock);
    if (mOwner == nullptr)
        return false;
    Signal(mOwner, Mask());
    return true;
}

ULONG TaskWakeup::Mask() const
{
    return mBit < 0 ? 0 : 1UL << mBit;
}

} // namespace matter::aros
