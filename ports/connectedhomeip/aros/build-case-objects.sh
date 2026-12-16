#!/bin/bash
set -euo pipefail
if [[ $# != 4 && $# != 5 && !( $# == 6 && $6 == --handshake ) ]]; then
    echo "Usage: bash $0 CONNECTEDHOMEIP APP_COMMON HOSTED_PAIR OUTPUT_DIR [FABRIC_BUILD [--handshake]]" >&2
    exit 2
fi

sdk=$(realpath "$1")
app_common=$(realpath "$2")
pair=$(realpath "$3")
output=$(realpath "$4")
port=$(cd -- "$(dirname -- "$0")" && pwd)
repo=$(cd -- "$port/../../.." && pwd)
if [[ $(git -C "$sdk" rev-parse HEAD) != 3bcdd56ba54fb88b2afb4bfef575014671df7aa7 ]]; then
    echo "Expected connectedhomeip v1.6.1.0 (3bcdd56ba5)" >&2
    exit 1
fi
"$pair/../../tools/disk-check.sh" "$output"
build=$(mktemp -d "$output/case-objects.XXXXXX")
mkdir -p "$build/src/system" "$build/src/protocols/secure_channel" "$build/generated/asn1"
cp "$sdk/src/system/SystemLayerImplSelect."{h,cpp} "$build/src/system/"
cp "$sdk/src/protocols/secure_channel/CASESession.cpp" "$build/src/protocols/secure_channel/"
patch --batch --forward -p1 -d "$build" -i "$port/system-layer.patch"
patch --batch --forward -p1 -d "$build" -i "$port/case-scheduler.patch"
python3 "$sdk/src/lib/asn1/gen_asn1oid.py" --output_file "$build/generated/asn1/ASN1OID.h"
udp_sources=()
if [[ ${6:-} == --handshake ]]; then
    mkdir -p "$build/src/inet" "$build/generated/inet"
    mkdir -p "$build/generated/app" "$build/generated/access"
    printf '%s\n' '#pragma once' '#define CHIP_CONFIG_IM_PRETTY_PRINT 0' >"$build/generated/app/AppBuildConfig.h"
    printf '%s\n' '#pragma once' '#define CHIP_CONFIG_USE_ACCESS_RESTRICTIONS 0' >"$build/generated/access/AccessBuildConfig.h"
    cp "$sdk/src/inet/UDPEndPointImplSockets.cpp" "$build/src/inet/"
    patch --batch --forward -p1 -d "$build" -i "$port/udp-endpoint.patch"
    sed 's/^#define INET_CONFIG_ENABLE_IPV4 1$/#define INET_CONFIG_ENABLE_IPV4 0/' \
        "$repo/tests/crypto-host/gen/inet/InetBuildConfig.h" >"$build/generated/inet/InetBuildConfig.h"
    udp_sources=("$build/src/inet/UDPEndPointImplSockets.cpp" "$sdk/src/inet/"{UDPEndPoint,InetError,IPPacketInfo}.cpp
                 "$sdk/src/transport/raw/UDP.cpp" "$sdk/src/protocols/secure_channel/PASESession.cpp"
                 "$sdk/src/setup_payload/"{SetupPayload,ManualSetupPayloadParser,QRCodeSetupPayloadParser,Base38Decode}.cpp
                 "$sdk/src/lib/core/TLVUtilities.cpp" "$sdk/src/lib/support/verhoeff/"{Verhoeff,Verhoeff10}.cpp
                 "$sdk/src/credentials/"{CertificationDeclaration,DeviceAttestationConstructor,DeviceAttestationCredsProvider}.cpp
                 "$sdk/src/credentials/attestation_verifier/"{DefaultDeviceAttestationVerifier,DeviceAttestationVerifier,TestPAAStore}.cpp
                 "$sdk/src/credentials/examples/"{DeviceAttestationCredsExample,ExampleDACs,ExamplePAI}.cpp
                 "$sdk/src/app/MessageDef/"{ArrayBuilder,ArrayParser,Builder,CommandDataIB,CommandPathIB,CommandStatusIB,InvokeRequestMessage,InvokeRequests,InvokeResponseIB,InvokeResponseIBs,InvokeResponseMessage,ListBuilder,ListParser,MessageBuilder,MessageDefHelper,MessageParser,Parser,StatusIB,StructBuilder,StructParser}.cpp
                 "$sdk/src/app/MessageDef/"{ReadRequestMessage,ReportDataMessage,AttributePathIB,AttributePathIBs,AttributeDataIB,AttributeStatusIB,AttributeReportIB,AttributeReportIBs,ClusterPathIB,DataVersionFilterIB,DataVersionFilterIBs,EventPathIB,EventPathIBs,EventFilterIB,EventFilterIBs,EventDataIB,EventStatusIB,EventReportIB,EventReportIBs}.cpp
                 "$sdk/src/app/data-model/"{StructDecodeIterator,WrappedStructEncoder}.cpp
                 "$sdk/src/protocols/interaction_model/StatusCode.cpp"
                 "$sdk/src/access/AccessControl.cpp" "$sdk/src/access/examples/ExampleAccessControlDelegate.cpp"
                 "$port/MatterDiscovery.cpp" "$sdk/src/lib/dnssd/"{ServiceNaming,TxtFields}.cpp
                 "$sdk/src/app/server/"{AclStorage,DefaultAclStorage}.cpp
                 "$repo/tests/ipv6/"{matter-case,matter-attestation,matter-session-discovery}.cpp)
fi

flags=(-std=gnu++17 -DCHIP_HAVE_CONFIG_H=1 -include "$port/ArosSocketHeaders.h"
       -I"$port" -I"$build/src" -I"$app_common" -I"$build/generated"
       -I"$repo/tests/crypto-host/gen" -I"$sdk/src" -I"$sdk/src/include"
       -I"$sdk/third_party/nlio/repo/include" -I"$sdk/third_party/nlassert/repo/include")
if [[ ${6:-} == --handshake ]]; then
    flags+=('-DINET_UDP_END_POINT_IMPL_CONFIG_FILE=<inet/UDPEndPointImplSockets.h>')
fi
"$pair/bin/x86_64-aros-g++" "${flags[@]}" -c "$build/src/protocols/secure_channel/CASESession.cpp" -o "$build/CASESession.o"
"$pair/bin/x86_64-aros-g++" "${flags[@]}" -c "$sdk/src/transport/SessionManager.cpp" -o "$build/SessionManager.o"
if [[ $# == 4 ]]; then
    echo "$build"
    exit 0
fi

fabric=$(realpath "$5")
if [[ ! -f "$fabric/chip/fabric.o" || ! -f "$fabric/libmbedmatter.a" ]]; then
    echo "Expected build-aros.py --fabric output in $fabric" >&2
    exit 1
fi

mkdir -p "$build/src/"{messaging,inet} "$build/generated/app/icd/server"
cp "$sdk/src/messaging/"{ReliableMessageContext,ReliableMessageMgr,ReliableMessageProtocolConfig}.cpp "$build/src/messaging/"
cp "$sdk/src/protocols/secure_channel/PairingSession.cpp" "$build/src/protocols/secure_channel/"
cp "$sdk/src/inet/IPAddress-StringFuncts.cpp" "$build/src/inet/"
patch --batch --forward -p1 -d "$build" -i "$port/case-link.patch"
# The hosted controller bench does not provide an ICD server.
printf '%s\n' '#pragma once' '#define CHIP_CONFIG_ENABLE_ICD_SERVER 0' >"$build/generated/app/icd/server/ICDServerBuildConfig.h"

(
    cd "$build"
    "$pair/bin/x86_64-aros-g++" "${flags[@]}" -DCHIP_DEVICE_CONFIG_MAX_DISCOVERED_IP_ADDRESSES=5 -c \
        "$build/src/messaging/"*.cpp "$sdk/src/messaging/"{ApplicationExchangeDispatch,ErrorCategory,ExchangeContext,ExchangeMessageDispatch,ExchangeMgr}.cpp \
        "$sdk/src/transport/"{CryptoContext,GroupPeerMessageCounter,SecureMessageCodec,SecureSession,SecureSessionTable,Session,SessionHolder,TransportMgrBase}.cpp \
        "$sdk/src/transport/raw/"{GroupcastTesting,MessageHeader,PeerAddress}.cpp \
        "$sdk/src/protocols/Protocols.cpp" "$build/src/protocols/secure_channel/PairingSession.cpp" \
        "$sdk/src/protocols/secure_channel/"{CASEDestinationId,MessageCounterManager,SessionEstablishmentExchangeDispatch,StatusReport}.cpp \
        "$sdk/src/credentials/GroupDataProviderImpl.cpp" "$sdk/src/inet/IPAddress.cpp" "$build/src/inet/IPAddress-StringFuncts.cpp" \
        "$sdk/src/lib/support/Pool.cpp" "$sdk/src/system/"{SystemClock,SystemLayer,SystemTimer,SystemError,SystemPacketBuffer,SystemMutex,TLVPacketBufferBackingStore}.cpp \
        "$build/src/system/SystemLayerImplSelect.cpp" "$port/"{InetInterfaceName,InterfaceSnapshot,PlatformEventSupport,SocketContext,TaskWakeup,TaskWorkQueue}.cpp \
        "${udp_sources[@]}"
)
binary="$build/test-case-link"
fabric_objects=()
for object in "$fabric/chip/"*.o; do
    if [[ ${6:-} == --handshake && $object == "$fabric/chip/fabric.o" ]]; then
        continue
    fi
    fabric_objects+=("$object")
done
if [[ ${6:-} == --handshake ]]; then
    binary="$build/test-case-handshake"
    "$pair/bin/x86_64-aros-g++" "${flags[@]}" -x c++ -c \
        "$app_common/clusters/OperationalCredentials/Commands.ipp" -o "$build/OperationalCredentialsCommands.o"
    "$pair/bin/x86_64-aros-g++" "${flags[@]}" -x c++ -c \
        "$app_common/clusters/GeneralCommissioning/Commands.ipp" -o "$build/GeneralCommissioningCommands.o"
    "$pair/bin/x86_64-aros-g++" "${flags[@]}" -x c++ -c \
        "$app_common/clusters/AccessControl/Structs.ipp" -o "$build/AccessControlStructs.o"
    "$pair/bin/x86_64-aros-g++" "${flags[@]}" -x c++ -c \
        "$app_common/clusters/OnOff/Commands.ipp" -o "$build/OnOffCommands.o"
fi
"$pair/bin/x86_64-aros-g++" -o "$binary" "$build/"*.o "${fabric_objects[@]}" "$fabric/libmbedmatter.a" -lpthread
echo "$binary"
