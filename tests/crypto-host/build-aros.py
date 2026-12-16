#!/usr/bin/env python3
"""Build the pinned SDK's crypto, keystore or fabric test for hosted AROS."""

import argparse
from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import shutil
import subprocess
import sys
import time

SDK_REVISION = "3bcdd56ba54fb88b2afb4bfef575014671df7aa7"
MATTER_MBEDTLS_OPTIONS = (
    "MBEDTLS_PKCS5_C",
    "MBEDTLS_X509_CREATE_C",
    "MBEDTLS_X509_CSR_PARSE_C",
    "MBEDTLS_X509_CSR_WRITE_C",
)


def compile_source(unit):
    compiler, flags, source, obj = unit
    log = obj.with_suffix(".log")
    with log.open("w") as output:
        result = subprocess.run(
            [compiler, *flags, "-c", source, "-o", obj],
            stdout=output, stderr=subprocess.STDOUT,
        )
    return log if result.returncode else None


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for argument in ("sdk", "mbedtls", "aros-config", "aros-hooks", "pair", "output"):
        parser.add_argument(f"--{argument}", required=True, type=Path)
    target = parser.add_mutually_exclusive_group()
    target.add_argument("--keystore", action="store_true", help="build the operational key persistence test")
    target.add_argument("--fabric", action="store_true", help="build the fabric and certificate persistence test")
    target.add_argument("--sessions", action="store_true", help="build the secure-session and UDP tests")
    args = parser.parse_args()
    sdk, mbedtls, config, hooks, pair, output = (
        path.resolve() for path in
        (args.sdk, args.mbedtls, args.aros_config, args.aros_hooks, args.pair, args.output)
    )
    fixtures = Path(__file__).resolve().parent
    revision = subprocess.check_output(
        ["git", "-C", sdk, "rev-parse", "HEAD"], text=True,
    ).strip()
    if revision != SDK_REVISION:
        parser.error(f"connectedhomeip must be at {SDK_REVISION}; found {revision}")
    subprocess.run([pair.parents[1] / "tools/disk-check.sh", output], check=True)
    mbed_objects = output / "mbedtls"
    chip_objects = output / "chip"
    asn1 = output / "generated/asn1"
    for directory in (mbed_objects, chip_objects, asn1):
        directory.mkdir(parents=True, exist_ok=True)
    subprocess.run([
        sys.executable, sdk / "src/lib/asn1/gen_asn1oid.py",
        "--output_file", asn1 / "ASN1OID.h",
    ], check=True)

    cc = pair / "bin/x86_64-aros-gcc"
    cxx = pair / "bin/x86_64-aros-g++"
    gtest = sdk / "third_party/googletest/googletest"
    common = [
        "-O1", '-DMBEDTLS_CONFIG_FILE="mbedtls_aros_config.h"',
        *(f"-D{option}" for option in MATTER_MBEDTLS_OPTIONS),
        f"-I{config}", f"-I{mbedtls / 'include'}",
    ]
    cpp_flags = [
        *common, "-std=gnu++17", "-DCHIP_HAVE_CONFIG_H=1",
        "-Wno-deprecated-declarations",
        *(f"-I{path}" for path in (
            output / "generated", fixtures / "gen", sdk / "src", sdk / "src/include",
            sdk / "third_party/nlio/repo/include", sdk / "third_party/nlassert/repo/include",
        )),
    ]
    mbed_sources = [
        path for path in sorted((mbedtls / "library").glob("*.c"))
        if path.name != "net_sockets.c"
    ]
    mbed_sources.extend(hooks / name for name in (
        "mbedtls_platform_aros.c", "mbedtls_entropy_aros.c",
    ))
    # The first entry of the shared list is the host logging shim.
    _, *source_list = (fixtures / "srcs.txt").read_text().splitlines()
    if args.keystore or args.fabric:
        source_list = [name for name in source_list if "/tests/" not in name and not name.endswith("/TestPAAStore.cpp")]
    if args.sessions:
        source_list = [name for name in source_list if not name.endswith("/TestChipCryptoPAL.cpp")]
    chip_sources = [
        fixtures / "host-glue/LoggingHost.cpp",
        *(sdk / name for name in source_list),
    ]
    binary_name = "test-crypto"
    if args.keystore or args.fabric:
        repo = fixtures.parents[1]
        port = repo / "ports/connectedhomeip/aros"
        cpp_flags.append(f"-I{port}")
        chip_sources.extend((
            sdk / "src/crypto/PersistentStorageOperationalKeystore.cpp",
            port / "FileStorage.cpp",
        ))
        if args.fabric:
            binary_name = "test-fabric"
            build_time = int(os.environ.get("SOURCE_DATE_EPOCH", int(time.time())))
            if not 946684800 <= build_time <= 0xffffffff:
                parser.error("firmware build time must fit the Matter UTC timestamp")
            cpp_flags.extend((f"-DMATTER_AROS_BUILD_UNIX_SECONDS={build_time}", f"-I{sdk / 'src/credentials'}"))
            source = Path("src/credentials/LastKnownGoodTime.cpp")
            (output / source.parent).mkdir(parents=True, exist_ok=True)
            shutil.copyfile(sdk / source, output / source)
            subprocess.run([
                "patch", "--batch", "--forward", "-p1", "-d", output,
                "-i", port / "last-known-good-time.patch",
            ], check=True)
            chip_sources.extend((
                sdk / "src/credentials/FabricTable.cpp",
                sdk / "src/credentials/CHIPCertFromX509.cpp",
                sdk / "src/credentials/PersistentStorageOpCertStore.cpp",
                output / source,
                repo / "tests/matter-storage/fabric.cpp",
            ))
        else:
            binary_name = "test-keystore"
            chip_sources.append(repo / "tests/matter-storage/keystore.cpp")
    else:
        cpp_flags.extend((
            "-DCHIP_CONFIG_TEST_GOOGLETEST=1", "-DGTEST_HAS_PTHREAD=0",
            "-DGTEST_HAS_POSIX_RE=0", f"-I{gtest}", f"-I{gtest / 'include'}",
        ))
        chip_sources.extend((gtest / "src/gtest-all.cc", gtest / "src/gtest_main.cc"))
        if args.sessions:
            binary_name = "test-sessions"
            repo = fixtures.parents[1]
            port = repo / "ports/connectedhomeip/aros"
            cpp_flags.extend((f"-I{port}", "-include", str(port / "ArosSocketHeaders.h")))
            chip_sources.extend((
                sdk / "src/crypto/tests/TestSessionKeystore.cpp",
                sdk / "src/transport/tests/TestSecureSession.cpp",
                sdk / "src/transport/CryptoContext.cpp",
                sdk / "src/transport/SecureMessageCodec.cpp",
                sdk / "src/transport/raw/MessageHeader.cpp",
                sdk / "src/system/SystemPacketBuffer.cpp",
                sdk / "src/system/SystemMutex.cpp",
                port / "SocketContext.cpp",
                repo / "tests/ipv6/matter-secure-udp.cpp",
            ))
    c_flags = [*common, f"-I{mbedtls / 'library'}", "-Wno-pointer-sign"]
    units = [
        (cc, c_flags, path, mbed_objects / f"{path.stem}.o") for path in mbed_sources
    ] + [
        (cxx, cpp_flags, path, chip_objects / f"{path.stem}.o") for path in chip_sources
    ]
    with ThreadPoolExecutor(max_workers=4) as pool:
        failures = [log for log in pool.map(compile_source, units) if log is not None]
    if failures:
        for log in failures:
            print(log, file=sys.stderr)
            print(log.read_text(errors="replace"), file=sys.stderr)
        return 1

    # Matter uses its own static mbedTLS variant instead of replacing the SDK's.
    archive = output / "libmbedmatter.a"
    subprocess.run([
        pair / "bin/x86_64-aros-ar", "rcs", archive,
        *(obj for compiler, _, _, obj in units if compiler == cc),
    ], check=True)
    binary = output / binary_name
    subprocess.run([
        cxx, "-o", binary, *(obj for compiler, _, _, obj in units if compiler == cxx),
        archive, "-lpthread",
    ], check=True)
    print(binary)
    return 0


if __name__ == "__main__":
    sys.exit(main())
