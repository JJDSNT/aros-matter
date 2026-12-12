/*
 * btnamebuf - where bluetooth.library keeps a radio's local name.
 *
 * Runs in the AROS Shell against the virtual radio (DEVS:Bluetooth/
 * vbthci.device unit 0 by default, added here). Checks:
 *
 *  - the pointer BHA_LocalName hands out stays valid: a new name is
 *    written over the old one, the pointer stays the same and shows it
 *    (before: each name was a new allocation and the old one was freed
 *    under the reader);
 *  - a name longer than HCI's 248 bytes is cut, not overrun;
 *  - adding and removing the radio does not lose memory: the free memory
 *    is compared before and after CYCLES add/remove rounds (before: one
 *    bth_WantedName block was never freed per removed radio). Reported as
 *    bytes per cycle; a check, not a pass/fail on its own.
 *
 * Output: one "ok"/"FAIL" line per check, then "btnamebuf: N passed, M failed".
 *
 * Usage: btnamebuf [device [unit [cycles]]]
 */

#include <exec/types.h>
#include <exec/memory.h>
#include <dos/dos.h>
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

static STRPTR name_ptr(void)
{
    STRPTR name = NULL;

    btLockReadBase();
    btGetAttrs(BGA_HARDWARE, radio, BHA_LocalName, &name, TAG_END);
    btUnlockBase();
    return name;
}

static void check(int ok, const char *what, const char *detail)
{
    printf("%s  %-48s %s\n", ok ? "ok  " : "FAIL", what, detail);
    if(ok) {
        passed++;
    } else {
        failed++;
    }
}

/* wait (up to 5 s) for the radio's name to read 'want' */
static int wait_name(const char *want)
{
    int i;

    for(i = 0; i < 50; i++) {
        STRPTR now = name_ptr();
        if(now && !strcmp((char *) now, want)) {
            return 1;
        }
        Delay(5);
    }
    return 0;
}

static void set_own(const char *name)
{
    btSetAttrs(BGA_HARDWARE, radio, BHA_LocalName, (IPTR) name, TAG_END);
}

static APTR add_radio(const char *dev, ULONG unit)
{
    APTR bth = btAddHardware((STRPTR) dev, unit);

    if(bth && !btEnumerateHardware(bth)) {
        btRemHardware(bth);
        bth = NULL;
    }
    return bth;
}

int main(int argc, char **argv)
{
    const char *dev = (argc > 1) ? argv[1] : "DEVS:Bluetooth/vbthci.device";
    ULONG unit = (argc > 2) ? strtoul(argv[2], NULL, 0) : 0;
    int cycles = (argc > 3) ? atoi(argv[3]) : 40;
    char detail[400], longname[301], second[201];
    STRPTR p1, p2;
    ULONG before, after;
    int i, ok;

    if(!(BluetoothBase = OpenLibrary((CONST_STRPTR) "bluetooth.library", 1))) {
        printf("btnamebuf: no bluetooth.library\n");
        return RETURN_FAIL;
    }
    if(!(radio = add_radio(dev, unit))) {
        printf("btnamebuf: could not add %s unit %lu\n", dev, (unsigned long) unit);
        CloseLibrary(BluetoothBase);
        return RETURN_FAIL;
    }

    set_own("First name");
    ok = wait_name("First name");
    p1 = name_ptr();
    snprintf(detail, sizeof(detail), "'%s' at %p", p1 ? (char *) p1 : "(none)", (void *) p1);
    check(ok, "name set", detail);

    /* a name of a very different size: a new allocation would not land
       where the old one was */
    memset(second, 'S', sizeof(second) - 1);
    second[sizeof(second) - 1] = 0;
    set_own(second);
    ok = wait_name(second);
    p2 = name_ptr();
    snprintf(detail, sizeof(detail), "%p -> %p", (void *) p1, (void *) p2);
    check(ok && (p1 == p2), "same pointer after a longer name", detail);
    check(p1 && !strcmp((char *) p1, second), "the old pointer shows the new name",
          (p1 && !strcmp((char *) p1, second)) ? "yes" : "no");

    memset(longname, 'x', sizeof(longname) - 1);
    longname[sizeof(longname) - 1] = 0;
    set_own(longname);
    for(i = 0; i < 50; i++) {
        STRPTR now = name_ptr();
        if(now && (now[0] == 'x')) {
            break;
        }
        Delay(5);
    }
    p2 = name_ptr();
    snprintf(detail, sizeof(detail), "%lu bytes", (unsigned long) (p2 ? strnlen((char *) p2, 400) : 0));
    check(p2 && (p2[0] == 'x') && (strnlen((char *) p2, 400) <= 248), "a 300-byte name is cut to HCI's 248", detail);

    btRemHardware(radio);
    radio = NULL;

    /* one round first, so whatever is allocated once is out of the count */
    if((radio = add_radio(dev, unit))) {
        set_own("Cycle");
        wait_name("Cycle");
        btRemHardware(radio);
        radio = NULL;
    }
    Delay(25);
    before = AvailMem(MEMF_ANY);
    for(i = 0; i < cycles; i++) {
        if(!(radio = add_radio(dev, unit))) {
            break;
        }
        set_own("Cycle");
        wait_name("Cycle");
        btRemHardware(radio);
        radio = NULL;
    }
    Delay(25);
    after = AvailMem(MEMF_ANY);
    snprintf(detail, sizeof(detail), "%d cycles, %ld bytes lost, %ld per cycle", i,
             (long) before - (long) after, i ? ((long) before - (long) after) / i : 0);
    printf("info  %-48s %s\n", "memory over add/remove", detail);

    printf("btnamebuf: %d passed, %d failed\n", passed, failed);
    CloseLibrary(BluetoothBase);
    return failed ? RETURN_ERROR : RETURN_OK;
}
