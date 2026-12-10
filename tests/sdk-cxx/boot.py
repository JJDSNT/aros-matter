"""Run one standalone AROS SDK probe in a writable hosted guest."""
import re
import shutil
import subprocess
import sys
from pathlib import Path

guest, executable, log = (Path(arg).resolve() for arg in sys.argv[1:4])
probe = guest / "C/sdk-cxx-test"
output = guest / "sdk-cxx-test.log"
startup = guest / "S/Startup-Sequence"
original = startup.read_bytes()
shutil.copy2(executable, probe)
output.write_text("")
arguments = " ".join(sys.argv[4:])
try:
    startup.write_text(
        f"FailAt 21\nStack 65536\nC:sdk-cxx-test >SYS:sdk-cxx-test.log {arguments}\nC:Shutdown\n"
    )
    with log.open("wb") as boot_log:
        try:
            result = subprocess.run(
                ["./boot/linux/AROSBootstrap"], cwd=guest,
                input=b"Execute S:Startup-Sequence\nEndCLI\n",
                stdout=boot_log, stderr=subprocess.STDOUT, timeout=12,
            )
        except subprocess.TimeoutExpired:
            result = None
finally:
    startup.write_bytes(original)

print(output.read_text(), end="")
if result is None:
    print("guest timeout")
    sys.exit(1)
if re.search(r"Trap signal|\[UserAlert\]|task suspended", log.read_text(errors="replace")):
    print("guest trap")
    sys.exit(1)
sys.exit(result.returncode)
