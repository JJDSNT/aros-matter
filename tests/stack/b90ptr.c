/*
 * b90ptr - B90: Intuition's pointer when the display driver refuses a new
 * one. Run on the emulated Amiga with a ROM built with
 * tests/stack/repro/b90-trace.patch: every step writes a "B90T" mark on the
 * serial output, between the trace's NEW/GET/REL/FREE/SHAPE/POS lines, and
 * moves the mouse (input.device) so that the monitor writes the position
 * into the pointer it shows (POS). On ECS a 16 pixel wide pointer is
 * accepted and a 32 pixel one refused; on AGA both are accepted, a 128 pixel
 * one refused.
 *
 *  1  a window on the Workbench screen: its pointer refused, accepted,
 *     refused, accepted (3 times), then the default (from pointer.prefs);
 *     the window closed and its pointers disposed
 *  2  a screen of its own with a window and an accepted pointer: the window
 *     closed, the pointer object disposed (the screen keeps the last
 *     reference), then the screen closed
 *  3  the same with a refused pointer
 *
 * Reading the trace: after a "FREE p=X" no "POS ... p=X" nor "SHAPE ...
 * old=X" may follow (the monitor would show a freed pointer); at the end
 * every pointer the program made must have reached FREE.
 */
#include <aros/debug.h>
#include <devices/input.h>
#include <devices/inputevent.h>
#include <exec/memory.h>
#include <intuition/intuition.h>
#include <intuition/pointerclass.h>
#include <intuition/screens.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <proto/graphics.h>
#include <proto/intuition.h>
#include <stdio.h>
#include <string.h>

static struct MsgPort *port;
static struct IOStdReq *io;

static void mark(const char *what)
{
    bug("B90T %s\n", what);
    printf("%s\n", what);
}

/* The mouse moved a few pixels and back: each move a SetPointerPos() */
static void wiggle(void)
{
    struct InputEvent ie;
    int i;

    for (i = 0; i < 4; i++)
    {
        memset(&ie, 0, sizeof(ie));
        ie.ie_Class = IECLASS_RAWMOUSE;
        ie.ie_Code = IECODE_NOBUTTON;
        ie.ie_X = (i & 1) ? -3 : 3;
        ie.ie_Y = (i & 1) ? -2 : 2;
        io->io_Command = IND_WRITEEVENT;
        io->io_Data = &ie;
        io->io_Length = sizeof(ie);
        DoIO((struct IORequest *)io);
        Delay(5);
    }
}

static Object *make_pointer(UWORD width, UWORD height)
{
    struct BitMap *bm = AllocBitMap(width, height, 2, BMF_CLEAR, NULL);
    Object *p;

    if (!bm)
        return NULL;
    /* a filled square: plane 0 set */
    memset(bm->Planes[0], 0xff, bm->BytesPerRow * height);
    p = NewObject(NULL, POINTERCLASS,
                  POINTERA_BitMap, (IPTR)bm,
                  POINTERA_WordWidth, (width + 15) / 16,
                  POINTERA_XResolution, POINTERXRESN_SCREENRES,
                  POINTERA_YResolution, POINTERYRESN_SCREENRESASPECT,
                  TAG_DONE);
    /* the pointer object keeps a copy of the image */
    FreeBitMap(bm);
    return p;
}

/* Steps 2 and 3: a screen whose last pointer reference is the screen's */
static void own_screen(UWORD width, const char *name)
{
    char m[80];
    struct Screen *scr;
    struct Window *win;
    Object *p;

    snprintf(m, sizeof(m), "%s: open screen", name); mark(m);
    scr = OpenScreenTags(NULL, SA_Depth, 2, SA_Title, (IPTR)name,
                         SA_Type, CUSTOMSCREEN, TAG_DONE);
    if (!scr) { mark("no screen"); return; }
    win = OpenWindowTags(NULL, WA_CustomScreen, (IPTR)scr, WA_Left, 20,
                         WA_Top, 20, WA_Width, 200, WA_Height, 80,
                         WA_Activate, TRUE, WA_Title, (IPTR)name, TAG_DONE);
    p = make_pointer(width, 16);
    if (win && p)
    {
        Delay(25);
        snprintf(m, sizeof(m), "%s: set pointer %u px", name, width); mark(m);
        SetWindowPointer(win, WA_Pointer, (IPTR)p, TAG_DONE);
        wiggle();
        snprintf(m, sizeof(m), "%s: close window", name); mark(m);
        CloseWindow(win); win = NULL;
        wiggle();
        snprintf(m, sizeof(m), "%s: dispose pointer", name); mark(m);
        DisposeObject(p); p = NULL;
        wiggle();
    }
    if (win) CloseWindow(win);
    if (p) DisposeObject(p);
    snprintf(m, sizeof(m), "%s: close screen", name); mark(m);
    CloseScreen(scr);
    wiggle();
    snprintf(m, sizeof(m), "%s: done", name); mark(m);
}

int main(int argc, char **argv)
{
    UWORD wide = (argc > 1 && argv[1][0] == 'a') ? 128 : 32;
    struct Window *win;
    Object *small, *big;
    int i;

    port = CreateMsgPort();
    io = (struct IOStdReq *)CreateIORequest(port, sizeof(*io));
    if (!io || OpenDevice("input.device", 0, (struct IORequest *)io, 0))
    {
        printf("no input.device\n");
        return 20;
    }

    mark("start");
    wiggle();

    /* 1: alternating on the Workbench screen */
    win = OpenWindowTags(NULL, WA_Left, 40, WA_Top, 40, WA_Width, 240,
                         WA_Height, 80, WA_Activate, TRUE,
                         WA_Title, (IPTR)"b90ptr", TAG_DONE);
    small = make_pointer(16, 16);
    big = make_pointer(wide, 16);
    if (win && small && big)
    {
        Delay(25);
        for (i = 0; i < 3; i++)
        {
            mark("1: refused pointer");
            SetWindowPointer(win, WA_Pointer, (IPTR)big, TAG_DONE);
            wiggle();
            mark("1: accepted pointer");
            SetWindowPointer(win, WA_Pointer, (IPTR)small, TAG_DONE);
            wiggle();
        }
        mark("1: default pointer");
        SetWindowPointer(win, WA_Pointer, (IPTR)NULL, TAG_DONE);
        wiggle();
    }
    else
        mark("1: no window or pointers");
    mark("1: close window, dispose pointers");
    if (win) CloseWindow(win);
    if (small) DisposeObject(small);
    if (big) DisposeObject(big);
    wiggle();

    own_screen(16, "2 accepted");
    own_screen(wide, "3 refused");

    mark("end");
    CloseDevice((struct IORequest *)io);
    DeleteIORequest((struct IORequest *)io);
    DeleteMsgPort(port);
    return 0;
}
