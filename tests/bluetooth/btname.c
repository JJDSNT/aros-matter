/*
 * btname - the radio's local name follows the system's host name.
 *
 * Runs in the AROS Shell against a radio (default: the virtual one,
 * DEVS:Bluetooth/vbthci.device unit 0, added if no radio is up) and checks
 * the precedence and the changes the stack has to follow on its own:
 *
 *   radio's own name (BHA_LocalName) > the prefs' (BGCA_LocalName)
 *   > first label of ENV:HOSTNAME > "AROS"
 *
 * Each step changes one thing and waits (up to 5 s) for BHA_LocalName.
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
static int passed, failed;

static void name_now(char *buf, size_t size)
{
    STRPTR name = NULL;

    btLockReadBase();
    btGetAttrs(BGA_HARDWARE, radio, BHA_LocalName, &name, TAG_END);
    snprintf(buf, size, "%s", name ? (char *) name : "(none)");
    btUnlockBase();
}

/* wait for the name to become 'want' (or, with stay, check it stays) */
static void expect(const char *step, const char *want, BOOL stay)
{
    char now[256];
    int i;

    for(i = 0; i < 50; i++) {
        name_now(now, sizeof(now));
        if(!stay && !strcmp(now, want)) {
            break;
        }
        if(stay && strcmp(now, want)) {
            break;
        }
        Delay(5);
    }
    if(!strcmp(now, want)) {
        printf("ok    %-44s '%s' (%d ms)\n", step, now, stay ? 5000 : i * 100);
        passed++;
    } else {
        printf("FAIL  %-44s '%s', expected '%s'\n", step, now, want);
        failed++;
    }
}

static void set_host(const char *name)
{
    if(name) {
        SetVar((STRPTR) "HOSTNAME", (STRPTR) name, strlen(name), GVF_GLOBAL_ONLY);
    } else {
        DeleteVar((STRPTR) "HOSTNAME", GVF_GLOBAL_ONLY);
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

static APTR first_radio(void)
{
    struct List *hwl = NULL;
    APTR bth = NULL;

    btLockReadBase();
    btGetAttrs(BGA_STACK, NULL, BSA_HardwareList, &hwl, TAG_END);
    if(hwl && hwl->lh_Head->ln_Succ) {
        bth = hwl->lh_Head;
    }
    btUnlockBase();
    return bth;
}

int main(int argc, char **argv)
{
    const char *dev = (argc > 1) ? argv[1] : "DEVS:Bluetooth/vbthci.device";
    ULONG unit = (argc > 2) ? strtoul(argv[2], NULL, 0) : 0;
    char oldhost[256], oldcfg[64];
    STRPTR cfg = NULL;
    LONG hostlen;
    BOOL added = FALSE;

    if(!(BluetoothBase = OpenLibrary((CONST_STRPTR) "bluetooth.library", 1))) {
        printf("btname: no bluetooth.library\n");
        return RETURN_FAIL;
    }
    hostlen = GetVar((STRPTR) "HOSTNAME", (STRPTR) oldhost, sizeof(oldhost), GVF_GLOBAL_ONLY);
    btLockReadBase();
    btGetAttrs(BGA_STACKCFG, NULL, BGCA_LocalName, &cfg, TAG_END);
    snprintf(oldcfg, sizeof(oldcfg), "%s", cfg ? (char *) cfg : "");
    btUnlockBase();

    if(!(radio = first_radio())) {
        if((radio = btAddHardware((STRPTR) dev, unit)) && btEnumerateHardware(radio)) {
            added = TRUE;
        } else {
            printf("btname: could not add %s unit %lu\n", dev, (unsigned long) unit);
            CloseLibrary(BluetoothBase);
            return RETURN_FAIL;
        }
    }
    printf("btname: radio up, HOSTNAME was '%s', prefs' name '%s'\n",
           (hostlen >= 0) ? oldhost : "(none)", oldcfg);

    set_cfg(NULL);
    set_own(NULL);
    set_host(NULL);
    expect("no host name: fallback", "AROS", FALSE);
    set_host("alpha.arosnet");
    expect("host name comes after the radio", "alpha", FALSE);
    set_host("beta");
    expect("host name changes", "beta", FALSE);
    set_host("Jos\xe9");
    expect("not a host name (Latin-1): fallback", "AROS", FALSE);
    set_host("beta");
    expect("host name back", "beta", FALSE);

    set_cfg("Custom name");
    expect("prefs' name set: it wins", "Custom name", FALSE);
    set_host("gamma.example");
    expect("host name changes under the prefs' name", "Custom name", TRUE);
    set_cfg(NULL);
    expect("prefs' name cleared: host name again", "gamma", FALSE);

    set_own("Own radio");
    expect("radio's own name: it wins", "Own radio", FALSE);
    set_cfg("Custom name");
    expect("prefs' name under the radio's own", "Own radio", TRUE);
    set_own(NULL);
    expect("radio's own name cleared: prefs' name", "Custom name", FALSE);
    set_cfg(NULL);
    expect("both cleared: host name", "gamma", FALSE);

    /* a controller that comes back (reset, firmware, reconnect) */
    if(added || (argc > 1)) {
        btRemHardware(radio);
        if((radio = btAddHardware((STRPTR) dev, unit)) && btEnumerateHardware(radio)) {
            expect("radio re-added: host name", "gamma", FALSE);
            set_cfg("Custom name");
            btRemHardware(radio);
            if((radio = btAddHardware((STRPTR) dev, unit)) && btEnumerateHardware(radio)) {
                expect("radio re-added: prefs' name", "Custom name", FALSE);
            } else {
                printf("FAIL  re-adding the radio\n");
                failed++;
            }
        } else {
            printf("FAIL  re-adding the radio\n");
            failed++;
        }
    }

    set_cfg(oldcfg[0] ? oldcfg : NULL);
    if(hostlen >= 0) {
        oldhost[hostlen] = 0;
        set_host(oldhost);
    } else {
        set_host(NULL);
    }
    if(added && radio) {
        btRemHardware(radio);
    }
    printf("btname: %d passed, %d failed\n", passed, failed);
    CloseLibrary(BluetoothBase);
    return failed ? RETURN_ERROR : RETURN_OK;
}
