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
 *  - a BGCA_LocalName change reaches the running radio (through the event
 *    handler, on BEHMB_CONFIGCHG), and clearing it gives the radio the
 *    default back;
 *  - BHA_LocalName survives unrelated config changes, until the
 *    effective stack name changes;
 *  - a radio enumerated before a configuration is loaded (the boot case:
 *    the USB radio is added before BTStackLoader) or imported takes the
 *    configuration's name (Kal's review of #2709, 2026-12-13).
 * The configuration is saved to T:btname.prefs for the load step.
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

static void toggle_connectable(void)
{
    ULONG connectable = 0;

    btGetAttrs(BGA_STACKCFG, NULL, BGCA_Connectable, &connectable, TAG_END);
    btSetAttrs(BGA_STACKCFG, NULL, BGCA_Connectable, !connectable, TAG_END);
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
    APTR form;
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
    expect("prefs' name set: the running radio has it", "Custom name", TRUE);
    set_cfg("Other name");
    expect("prefs' name changed: the running radio has it", "Other name", TRUE);
    set_cfg(NULL);
    expect("prefs' name cleared: the default again", "alpha.arosnet", TRUE);

    set_own("Own radio");
    expect("BHA_LocalName names the radio", "Own radio", TRUE);
    toggle_connectable();
    Delay(75); /* allow the event handler's configuration pass */
    expect("unrelated config keeps the application name", "Own radio", FALSE);
    set_host("beta.arosnet", GVF_GLOBAL_ONLY);
    toggle_connectable();
    expect("changed fallback reaches the running radio", "beta.arosnet", TRUE);
    set_host("alpha.arosnet", GVF_GLOBAL_ONLY);
    toggle_connectable();
    expect("restored fallback reaches the running radio", "alpha.arosnet", TRUE);

    set_cfg("Custom name");
    expect("then a prefs' name change names it", "Custom name", TRUE);

    if(readd()) {
        expect("radio re-added: prefs' name", "Custom name", TRUE);
    }

    /* the boot case: the radio comes first, with the default name, and the
       configuration that names it is loaded afterwards (BTStackLoader). The
       saved configuration lists this radio, so btParseCfg() keeps it. */
    set_cfg("Loaded name");
    if(!btSaveCfgToDisk((STRPTR) "T:btname.prefs", FALSE)) {
        printf("FAIL  saving T:btname.prefs\n");
        failed++;
    }
    set_cfg(NULL);
    if(readd()) {
        expect("radio added before the configuration: default", "alpha.arosnet", TRUE);
        if(btLoadCfgFromDisk((STRPTR) "T:btname.prefs")) {
            btParseCfg();
            expect("configuration loaded: the radio has its name", "Loaded name", TRUE);
        } else {
            printf("FAIL  loading T:btname.prefs\n");
            failed++;
        }
    }
    DeleteFile((STRPTR) "T:btname.prefs");

    /* the same with an imported configuration (Prefs/Bluetooth's Import) */
    set_cfg("Imported name");
    form = btWriteCfg(NULL);
    set_cfg(NULL);
    if(readd()) {
        expect("radio added before the import: default", "alpha.arosnet", TRUE);
        if(form && btReadCfg(NULL, form)) {
            btParseCfg();
            expect("configuration imported: the radio has its name", "Imported name", TRUE);
        } else {
            printf("FAIL  importing the configuration\n");
            failed++;
        }
    }
    btFreeVec(form);

    toggle_connectable(); /* restore the original setting */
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
