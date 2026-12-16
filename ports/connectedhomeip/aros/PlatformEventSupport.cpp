#include <system/PlatformEventSupport.h>
#include <system/SystemLayerImplSelect.h>

#include <memory>
#include <new>

namespace chip::System {

CriticalFailure PlatformEventing::ScheduleLambdaBridge(Layer &layer, LambdaBridge &&bridge)
{
    std::unique_ptr<LambdaBridge> pending(new (std::nothrow) LambdaBridge(bridge));
    if (!pending)
        return CHIP_ERROR_NO_MEMORY;
    const auto invoke = [](intptr_t argument) {
        std::unique_ptr<LambdaBridge> callback(reinterpret_cast<LambdaBridge *>(argument));
        (*callback)();
    };
    // Transfer ownership before waking the event loop.
    auto *callback = pending.release();
    const CHIP_ERROR error = static_cast<LayerImplSelect &>(layer).GetArosWorkQueue().ScheduleWork(
        invoke, reinterpret_cast<intptr_t>(callback));
    if (error != CHIP_NO_ERROR)
        delete callback;
    return error;
}

} // namespace chip::System
