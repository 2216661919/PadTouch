from pathlib import Path
here=Path("x11/lorie/src/main/cpp/lorie")
def change(name, before, after):
    f=here/name
    s=f.read_text()
    assert s.count(before)==1, (name,before[:50])
    f.write_text(s.replace(before,after))

f="xserver/InitOutput.c"
change("lorie.h","void lorieWakeServer(void);","void lorieEnableAdaptiveFrames(AChoreographer *);\nvoid lorieWakeServer(void);")
change("cmdentrypoint.cpp","    // Trigger it first time","    lorieEnableAdaptiveFrames(choreographer);\n    // Trigger it first time")
change(f, "#include <sys/eventfd.h>","#include <sys/eventfd.h>\n#include <android/looper.h>")
change(f, "static char *xstartup = NULL;", """// The looper is the sole owner of Choreographer callbacks. When the budget
// reaches zero, the first requester posts exactly one event to its looper.
// The stock continuous clock remains available for diagnostics and fallback.
enum { lorieTailFrames = 30 };
static int lorieFrameFd = -1;
static int lorieBudget = lorieTailFrames;
static uint64_t lastFrameUs;

static int lorieRearmFrame(int fd, __unused int events, void *data) {
    eventfd_t count;
    int rc;
    do { rc = eventfd_read(fd, &count); } while (rc < 0 && errno == EINTR);
    if (rc == 0) {
        AChoreographer_postFrameCallback(data, (AChoreographer_frameCallback) lorieChoreographerFrameCallback, data);
    }
    return 1;
}

void lorieEnableAdaptiveFrames(AChoreographer *choreographer) {
    ALooper *looper = ALooper_forThread();
    if (!looper || getenv("PADX_CONTINUOUS")) return;
    int fd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    if (fd < 0) return;
    if (ALooper_addFd(looper, fd, ALOOPER_POLL_CALLBACK, ALOOPER_EVENT_INPUT,
                      lorieRearmFrame, choreographer) != 1) { close(fd); return; }
    lorieFrameFd = fd;
}

static void lorieKeepAwake(void) {
    if (lorieFrameFd < 0) return;
    if (__atomic_exchange_n(&lorieBudget, lorieTailFrames, __ATOMIC_ACQ_REL) == 0) {
        int rc;
        do { rc = eventfd_write(lorieFrameFd, 1); } while (rc < 0 && errno == EINTR);
    }
}

// Only called on the X thread. Preserve a monotonic Present clock across
// idle intervals, without manufacturing a burst of stale redraws.
static void lorieCatchUp(uint64_t now, Bool frame) {
    uint64_t interval = pvfb->vblank_interval;
    if (lorieFrameFd >= 0 && lastFrameUs && interval && now > lastFrameUs + 3 * interval) {
        uint64_t elapsed = (now - lastFrameUs) / interval;
        pvfb->current_msc += elapsed;
        lastFrameUs += elapsed * interval;
    } else if (frame) {
        pvfb->current_msc++;
        lastFrameUs = now;
    }
}

static char *xstartup = NULL;""")
change(f, "    ddxRequestDone();\n}", """    ddxRequestDone();
    if (!pvfb || !pvfb->state || lorieFrameFd < 0) return;
    if (pvfb->vblank_queue.next != &pvfb->vblank_queue ||
        (pvfb->state->surfaceAvailable &&
        ((pvfb->damage && RegionNotEmpty(DamageRegion(pvfb->damage))) ||
         pvfb->state->cursor.moved || pvfb->state->cursor.updated ||
         pvfb->state->drawRequested)))
        lorieKeepAwake();
}""")
change(f,"    pvfb->current_msc++;\n    loriePerformVblanks();","    lorieCatchUp(GetTimeInMicros(), TRUE);\n    loriePerformVblanks();")
change(f,"    *msc = pvfb->current_msc;", "    lorieCatchUp(*ust, FALSE);\n    *msc = pvfb->current_msc;")
change(f,"    xorg_list_add(&vblank->link, &pvfb->vblank_queue);","    xorg_list_add(&vblank->link, &pvfb->vblank_queue);\n    lorieKeepAwake();")
change(f,"void lorieWakeServer(void) {","void lorieWakeServer(void) {\n    lorieKeepAwake();")
change(f,"    AChoreographer_postFrameCallback(d, (AChoreographer_frameCallback) lorieChoreographerFrameCallback, d);","""    if (lorieFrameFd < 0 || __atomic_fetch_sub(&lorieBudget, 1, __ATOMIC_ACQ_REL) > 1)
        AChoreographer_postFrameCallback(d, (AChoreographer_frameCallback) lorieChoreographerFrameCallback, d);""")
change(f,"        QueueWorkProc(lorieRedraw, NULL, NULL);\n        lorieWakeServer();","        QueueWorkProc(lorieRedraw, NULL, NULL);\n        eventfd_write(pvfb->eventFd, 1);")
