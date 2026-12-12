#!/bin/bash
# alsa-volume.sh [alsa-main.c] - the AHI ALSA driver's AHIC_OutputVolume_Query,
# run on the host over mixer ranges that do and do not start at 0 (PR #2665,
# Kal's review). The table, LinToLog(), LogToLin() and the query's case are
# cut from the given source, so the code tested is the driver's own text.
# Checks: mixer at its maximum -> 0x10000, at its minimum -> 0, the volume
# never falls as the mixer rises, an empty range (max <= min) -> 0, and
# LinToLog(query) gives back the 5-bit step the mixer is on.
set -e
SRC=${1:-$HOME/AROS-sdk-37ec9a9/workbench/devs/AHI/Drivers/Alsa/alsa-main.c}
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
{
  echo '#include <stdio.h>'
  echo 'typedef unsigned int ULONG; typedef int LONG; typedef unsigned short UWORD; typedef void *APTR;'
  echo 'struct AlsaBase { APTR al_MixerElem; LONG al_MinVolume; LONG al_MaxVolume; };'
  echo 'static LONG mixer_now; static LONG ALSA_MixerGetVolume(APTR e) { (void) e; return mixer_now; }'
  echo '#define AHIC_OutputVolume_Query 1'
  awk '/^static const ULONG table_5bit/ {f=1} f {print} f && /^};/ {f=0}' "$SRC"
  awk '/^static (UWORD|ULONG) (LinToLog|LogToLin)\(/ {f=1} f {print} f && /^}/ {f=0}' "$SRC"
  echo 'static ULONG query(struct AlsaBase *AlsaBase) { switch(AHIC_OutputVolume_Query) {'
  awk '/case AHIC_OutputVolume_Query:/ {f=1} f {print} f && /return 0;/ {exit}' "$SRC"
  echo '} return 0; }'
  cat <<'C'
static int fails;
static void check(int ok, const char *what, LONG min, LONG max, LONG now, ULONG got)
{
    if(!ok) { fails++; printf("FAIL %s: range [%d, %d], mixer %d -> 0x%x\n", what, min, max, now, got); }
}
int main(void)
{
    static const LONG r[][2] = { {0, 100}, {0, 65536}, {10, 74}, {-50, 0}, {-10239, 400},
                                 {-100, -20}, {0, 0}, {5, 5}, {0, -1} };
    unsigned k;
    for(k = 0; k < sizeof r / sizeof r[0]; k++) {
        struct AlsaBase b = { (APTR) &b, r[k][0], r[k][1] };
        LONG now; ULONG last = 0;
        if(b.al_MaxVolume <= b.al_MinVolume) {
            mixer_now = b.al_MinVolume;
            check(query(&b) == 0, "empty range", b.al_MinVolume, b.al_MaxVolume, mixer_now, query(&b));
            continue;
        }
        mixer_now = b.al_MaxVolume; check(query(&b) == 0x10000, "maximum", b.al_MinVolume, b.al_MaxVolume, mixer_now, query(&b));
        mixer_now = b.al_MinVolume; check(query(&b) == 0, "minimum", b.al_MinVolume, b.al_MaxVolume, mixer_now, query(&b));
        for(now = b.al_MinVolume; now <= b.al_MaxVolume; now++) {
            ULONG v; LONG step;
            mixer_now = now; v = query(&b);
            check(v >= last, "falls as the mixer rises", b.al_MinVolume, b.al_MaxVolume, now, v);
            step = 0x20 - (LONG) ((now - b.al_MinVolume) * 0x20 / (b.al_MaxVolume - b.al_MinVolume));
            check(LinToLog(v) == step, "LinToLog(query) is not the mixer's step", b.al_MinVolume, b.al_MaxVolume, now, v);
            last = v;
        }
    }
    printf("alsa-volume: %s\n", fails ? "FAILED" : "passed");
    return fails != 0;
}
C
} > "$T/t.c"
cc -std=c99 -Wall -Wno-unused-function -o "$T/t" "$T/t.c"
"$T/t" | awk '/^FAIL/ { k = $0; sub(/, mixer.*/, "", k); if(n[k]++ < 1) print; next } { print }'
