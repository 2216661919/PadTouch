from pathlib import Path
here=Path("x11/lorie/src/main/cpp/lorie")
def change(name, before, after):
    f=here/name
    s=f.read_text()
    assert s.count(before)==1, (name,before[:50])
    f.write_text(s.replace(before,after))

f="xserver/InitOutput.c"
# The server and client in this fork keep the same shared buffer layout.
# Only the enum is extended. No extra packets while the cursor is stationary.
change("lorie.h","    EVENT_HEARTBEAT,","    EVENT_HEARTBEAT,\n    EVENT_PAD_CURSOR_CHANGED,")
change("lorie.h","void lorieSendHeartbeat(void);","void lorieSendHeartbeat(void);\nvoid padPublishCursor(void);")
change("cmdentrypoint.cpp","void lorieSendHeartbeat(void) {","""void padPublishCursor(void) {
    if (conn_fd < 0) return;
    lorieEvent e = { .type = EVENT_PAD_CURSOR_CHANGED };
    write(conn_fd, &e, sizeof(e));
}

void lorieSendHeartbeat(void) {""")
change(f,"    lorieCollectDamage();\n\n    if (pvfb->state->drawRequested", """    lorieCollectDamage();

    // The Android client reads the latest coordinates from shared memory.
    // Watch X clients too (pointer warps have no Android input event).
    static uint32_t sent[6];
    const uint32_t latest[] = {
        pvfb->shared->cursor.x, pvfb->shared->cursor.y,
        pvfb->shared->cursor.xhot, pvfb->shared->cursor.yhot,
        pvfb->shared->cursor.width, pvfb->shared->cursor.height
    };
    if (memcmp(latest, sent, sizeof sent) != 0) {
        memcpy(sent, latest, sizeof sent);
        padPublishCursor();
    }

    if (pvfb->state->drawRequested""")
a="activity/activity.cpp"
change(a,"jmethodID clientConnectedStateChanged, resetIme, setRendererViewport;","jmethodID clientConnectedStateChanged, resetIme, setRendererViewport, padCursor;")
change(a,'        MainActivity.setRendererViewport = FindMethodOrDie(','''        MainActivity.padCursor = FindMethodOrDie(env, env->GetObjectClass(thiz), "onPadCursor", "()V", JNI_FALSE);
        MainActivity.setRendererViewport = FindMethodOrDie(''')
change(a,"                    setState(state);","""                    setState(state);
                    if (state) env->CallVoidMethod(thiz, MainActivity.padCursor);""")
change(a,"                case EVENT_HEARTBEAT: {","""                case EVENT_PAD_CURSOR_CHANGED: {
                    if (state) env->CallVoidMethod(thiz, MainActivity.padCursor);
                    break;
                }
                case EVENT_HEARTBEAT: {""")

change(f,"    pvfb->shared->cursor.x = x;", "    lorieKeepAwake();\n    pvfb->shared->cursor.x = x;")
