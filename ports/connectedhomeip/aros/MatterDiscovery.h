#pragma once

#include <lib/dnssd/Types.h>

#include <chrono>
#include <string>
#include <vector>

namespace matter::aros {

enum class MatterService { Commissionable, Operational };

struct MatterServiceInstance {
    std::string name;
    chip::Inet::InterfaceId interface;
};

// Bounded synchronous calls for the owning AROS task.
CHIP_ERROR BrowseMatterServices(MatterService type, std::chrono::milliseconds duration,
                                std::vector<MatterServiceInstance> &instances);
// Operational instance names stay in the browse result. The SDK's instanceName field holds commissioning names.
CHIP_ERROR ResolveMatterService(MatterService type, const MatterServiceInstance &instance,
                                chip::Dnssd::CommissionNodeData &result);

} // namespace matter::aros
