/*
 * btnamerace - a BGCA_LocalName change while radios come and go.
 *
 * A BGCA_LocalName change raises BEHMB_CONFIGCHG, and the event handler
 * sends the name to every radio. A radio's task
 * takes the base lock exclusively when it removes itself, so the sending
 * must neither use a radio that is gone nor wait for a task that waits for
 * the lock. A child process adds and removes the virtual radio
 * (DEVS:Bluetooth/vbthci.device unit 0) ROUNDS times while this one changes
 * the name over and over; both must finish (the script's timeout is the
 * hang detector).
 *
 * Output: progress lines, then "btnamerace: done" or a FAIL line.
 *
 * Usage: btnamerace [rounds]
 */

#include <exec/types.h>
#include <dos/dos.h>
#include <dos/dostags.h>
#include <libraries/bluetooth.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/bluetooth.h>

#include <stdio.h>
#include <stdlib.h>

struct Library *BluetoothBase;

static volatile int rounds = 30;
static volatile int done_rounds;
static volatile BOOL child_done;
static struct Task *parent;

static void child(void)
{
    int i;

    for(i = 0; i < rounds; i++) {
        APTR bth = btAddHardware((STRPTR) "DEVS:Bluetooth/vbthci.device", 0);
        if(bth) {
            btEnumerateHardware(bth);
            Delay(1 + (i % 3));
            btRemHardware(bth);
        }
        done_rounds = i + 1;
    }
    Forbid();
    child_done = TRUE;
    Signal(parent, SIGBREAKF_CTRL_F);
}

int main(int argc, char **argv)
{
    ULONG changes = 0;

    if(argc > 1) {
        rounds = atoi(argv[1]);
    }
    if(!(BluetoothBase = OpenLibrary((CONST_STRPTR) "bluetooth.library", 1))) {
        printf("btnamerace: no bluetooth.library\n");
        return RETURN_FAIL;
    }
    parent = FindTask(NULL);
    SetSignal(0, SIGBREAKF_CTRL_F);
    if(!CreateNewProcTags(NP_Entry, (IPTR) child, NP_Name, (IPTR) "btnamerace radio",
                          NP_Output, (IPTR) Output(), NP_CloseOutput, FALSE, TAG_END)) {
        printf("FAIL  no child process\n");
        CloseLibrary(BluetoothBase);
        return RETURN_FAIL;
    }
    while(!child_done) {
        btSetAttrs(BGA_STACKCFG, NULL, BGCA_LocalName,
                   (IPTR) ((changes & 1) ? "Race one" : "Race two"), TAG_END);
        changes++;
        if(!(changes % 100)) {
            printf("btnamerace: %lu name changes, %d radio rounds\n",
                   (unsigned long) changes, done_rounds);
        }
    }
    btSetAttrs(BGA_STACKCFG, NULL, BGCA_LocalName, (IPTR) NULL, TAG_END);
    printf("btnamerace: done, %lu name changes over %d radio rounds\n",
           (unsigned long) changes, done_rounds);
    CloseLibrary(BluetoothBase);
    return RETURN_OK;
}
