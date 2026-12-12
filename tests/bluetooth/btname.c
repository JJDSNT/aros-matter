/*
 * btname - the radio's local name: the configured one (BGCA_LocalName),
 * else the global HOSTNAME as it is, else "AROS" (PR #2709 after Kal's
 * review: no host name tracking, no per-radio precedence).
 *
 * Runs in the AROS Shell against the virtual radio (DEVS:Bluetooth/
 * vbthci.device unit 0 by default, added and removed here). Checks:
 *  - the default is taken when the radio is added: "AROS" without a host
 *    name, the global HOSTNAME whole ("alpha.arosnet");
 *  - a Shell's local HOSTNAME is not taken (GetVar GVF_GLOBAL_ONLY);
 *  - a BGCA_LocalName change reaches the running radio before btSetAttrs()
 *    returns, and clearing it gives the radio the default back;
 *  - BHA_LocalName still names one radio, until the next BGCA_LocalName.
 * The prefs' name and HOSTNAME are put back as they were at the end.
 * Output: one "ok"/"FAIL" line per step, then "btname: N passed, M failed".
 *
 * Usage: btname [device [unit]]
 */

#include <exec/types.h>
#include <dos/dos.h>
#include <dos/var.h>
#include <libraries/bluetooth.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/bluetooth.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct Library *BluetoothBase;

static APTR radio;
static const char *dev;
static ULONG unit;
static int passed, failed;

static void name_now(char *buf, size_t size)
{
    STRPTR name = NULL;

    btLockReadBase();
    btGetAttrs(BGA_HARDWARE, radio, BHA_LocalName, &name, TAG_END);
    snprintf(buf, size, "%s", name ? (char *) name : "(none)");
    btUnlockBase();
}

/* the name now, or (wait) after up to 5 s for it to become 'want' */
static void expect(const char *step, const char *want, BOOL wait)
{
    char now[256];
    int i;

    for(i = 0; i < (wait ? 50 : 1); i++) {
        name_now(now, sizeof(now));
        if(!strcmp(now, want)) {
            break;
        }
        Delay(5);
    }
    if(!strcmp(now, want)) {
        printf("ok    %-50s '%s'\n", step, now);
        passed++;
    } else {
        printf("FAIL  %-50s '%s', expected '%s'\n", step, now, want);
        failed++;
    }
}

static void set_host(const char *name, ULONG flags)
{
    if(name) {
        SetVar((STRPTR) "HOSTNAME", (STRPTR) name, strnlen(name, 255), flags);
    } else {
        DeleteVar((STRPTR) "HOSTNAME", flags);
    }
}

static void set_cfg(const char *name)
{
    btSetAttrs(BGA_STACKCFG, NULL, BGCA_LocalName, (IPTR) name, TAG_END);
}

static void set_own(const char *name)
{
    btSetAttrs(BGA_HARDWARE, radio, BHA_LocalName, (IPTR) name, TAG_END);
}

static BOOL readd(void)
{
    if(radio) {
        btRemHardware(radio);
    }
    radio = btAddHardware((STRPTR) dev, unit);
    if(radio && !btEnumerateHardware(radio)) {
        btRemHardware(radio);
        radio = NULL;
    }
    if(!radio) {
        printf("FAIL  re-adding the radio\n");
        failed++;
    }
    return radio != NULL;
}

int main(int argc, char **argv)
{
    char oldhost[256], oldcfg[64];
    STRPTR cfg = NULL;
    LONG hostlen;

    dev = (argc > 1) ? argv[1] : "DEVS:Bluetooth/vbthci.device";
    unit = (argc > 2) ? strtoul(argv[2], NULL, 0) : 0;
    if(!(BluetoothBase = OpenLibrary((CONST_STRPTR) "bluetooth.library", 1))) {
        printf("btname: no bluetooth.library\n");
        return RETURN_FAIL;
    }
    hostlen = GetVar((STRPTR) "HOSTNAME", (STRPTR) oldhost, sizeof(oldhost), GVF_GLOBAL_ONLY);
    btLockReadBase();
    btGetAttrs(BGA_STACKCFG, NULL, BGCA_LocalName, &cfg, TAG_END);
    snprintf(oldcfg, sizeof(oldcfg), "%s", cfg ? (char *) cfg : "");
    btUnlockBase();
    printf("btname: HOSTNAME was '%s', prefs' name '%s'\n",
           (hostlen >= 0) ? oldhost : "(none)", oldcfg);

    set_cfg(NULL);
    set_host(NULL, GVF_GLOBAL_ONLY);
    if(readd()) {
        expect("no name, no host name: AROS", "AROS", TRUE);
    }
    set_host("alpha.arosnet", GVF_GLOBAL_ONLY);
    if(readd()) {
        expect("host name: taken whole", "alpha.arosnet", TRUE);
    }
    set_host("shell-local", GVF_LOCAL_ONLY);
    if(readd()) {
        expect("a Shell's local HOSTNAME is not taken", "alpha.arosnet", TRUE);
    }
    set_host(NULL, GVF_LOCAL_ONLY);

    set_cfg("Custom name");
    expect("prefs' name set: the running radio has it", "Custom name", FALSE);
    set_cfg("Other name");
    expect("prefs' name changed: the running radio has it", "Other name", FALSE);
    set_cfg(NULL);
    expect("prefs' name cleared: the default again", "alpha.arosnet", FALSE);

    set_own("Own radio");
    expect("BHA_LocalName names the radio", "Own radio", TRUE);
    set_cfg("Custom name");
    expect("then a prefs' name change names it", "Custom name", FALSE);

    if(readd()) {
        expect("radio re-added: prefs' name", "Custom name", TRUE);
    }

    set_cfg(oldcfg[0] ? oldcfg : NULL);
    if(hostlen >= 0) {
        oldhost[hostlen] = 0;
        set_host(oldhost, GVF_GLOBAL_ONLY);
    } else {
        set_host(NULL, GVF_GLOBAL_ONLY);
    }
    if(radio) {
        btRemHardware(radio);
    }
    printf("btname: %d passed, %d failed\n", passed, failed);
    CloseLibrary(BluetoothBase);
    return failed ? RETURN_ERROR : RETURN_OK;
}
