#include "hints.h"
#include "check.h"
#include "probe.h"

static void packet(Probe *p, const char *want) {
    char data[32];
    ssize_t n = recv(p->fd, data, sizeof data, 0);
    if (!want) {
        CHECK(n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK));
        return;
    }
    CHECK(n == (ssize_t)strlen(want) && memcmp(data, want, (size_t)n) == 0);
}

static void disabled(Probe *p, const char *path) {
    if (path)
        CHECK(g_setenv("PADTOUCH_SOCKET", path, TRUE));
    else
        g_unsetenv("PADTOUCH_SOCKET");
    CHECK(!pt_hint_show());
    packet(p, NULL);
}

static Probe p;
static void cleanup(void) {
    probe_close(&p);
}

int main(void) {
    CHECK(probe_open(&p));
    CHECK(atexit(cleanup) == 0);
    CHECK(pt_hints_enabled());
    CHECK(pt_hint_show());
    packet(&p, "ime");
    CHECK(pt_hint_blur(184));
    packet(&p, "blur184");
    CHECK(pt_hint_blur(UINT32_MAX));
    packet(&p, "blur4294967295");
    CHECK(!pt_hint_blur(0));
    packet(&p, NULL);
    disabled(&p, NULL);
    disabled(&p, "");
    CHECK(!pt_hints_enabled());
    disabled(&p, "hint");
    char path[512];
    memset(path, 'a', sizeof(path));
    path[0] = '/';
    path[sizeof(path) - 1] = 0;
    disabled(&p, path);
    char *link = g_build_filename(p.dir, "link", NULL);
    CHECK(symlink(p.addr.sun_path, link) == 0);
    disabled(&p, link);
    CHECK(unlink(link) == 0);
    g_free(link);
    disabled(&p, p.dir);
    CHECK(chmod(p.addr.sun_path, 0660) == 0);
    disabled(&p, p.addr.sun_path);
    CHECK(chmod(p.addr.sun_path, 0600) == 0);
    CHECK(pt_hint_show());
    packet(&p, "ime");
    packet(&p, NULL);
    probe_close(&p);
    CHECK(!pt_hint_show());
    g_unsetenv("PADTOUCH_SOCKET");
    printf("%u local socket checks passed\n", checks);
    return 0;
}
