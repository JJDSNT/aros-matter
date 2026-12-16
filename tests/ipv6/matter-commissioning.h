#pragma once

#include <credentials/GroupDataProvider.h>
#include <credentials/TestOnlyLocalCertificateAuthority.h>
#include <messaging/ExchangeMgr.h>
#include <system/SystemLayerImplSelect.h>

// Transaction state for the hosted test responder.
class CommissioningBench
{
public:
    CommissioningBench(chip::System::LayerImplSelect &system, chip::FabricTable &table,
                       chip::Credentials::GroupDataProvider &provider) :
        layer(system), fabrics(table), groups(provider)
    {}
    ~CommissioningBench();

    CHIP_ERROR Arm(uint16_t seconds);
    CHIP_ERROR Complete();
    void Revert();

    chip::System::LayerImplSelect &layer;
    chip::FabricTable &fabrics;
    chip::Credentials::GroupDataProvider &groups;
    chip::FabricIndex staged = chip::kUndefinedFabricIndex;
    chip::NodeId admin = chip::kUndefinedNodeId;
    bool armed = false;
    bool expired = false;
    CHIP_ERROR cleanupError = CHIP_NO_ERROR;

private:
    static void Expire(chip::System::Layer *, void *context);
};

bool StageOperationalCredentials(CommissioningBench &installation, chip::Messaging::ExchangeManager &client,
                                 chip::Messaging::ExchangeManager &server, const chip::SessionHandle &session,
                                 chip::Credentials::TestOnlyLocalCertificateAuthority &ca, chip::FabricId fabricId,
                                 chip::NodeId node, chip::NodeId admin, chip::ByteSpan ipk, uint16_t failSafeSeconds);

bool CompleteCommissioning(CommissioningBench &installation, chip::Messaging::ExchangeManager &client,
                           chip::Messaging::ExchangeManager &server, const chip::SessionHandle &session);
