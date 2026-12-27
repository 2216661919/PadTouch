#pragma once
// Test helper. A temporary, owner-only local directory. No network connection.
#include <glib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/stat.h>
#include <errno.h>
#include <stdlib.h>

typedef struct {
    int fd;
    char *dir;
    struct sockaddr_un addr;
    gboolean bound;
} Probe;
static void probe_close(Probe *p) {
    if (p->fd >= 0) {
        close(p->fd);
        p->fd = -1;
    }
    if (p->bound) {
        unlink(p->addr.sun_path);
        p->bound = FALSE;
    }
    if (p->dir) {
        rmdir(p->dir);
        g_free(p->dir);
        p->dir = NULL;
    }
}
static gboolean probe_open(Probe *p) {
    *p = (Probe){.fd = -1};
    p->dir = g_dir_make_tmp("padtouch-XXXXXX", NULL);
    if (!p->dir)
        return FALSE;
    p->addr.sun_family = AF_UNIX;
    int n = g_snprintf(p->addr.sun_path, sizeof p->addr.sun_path, "%s/hint", p->dir);
    if (n < 1 || n >= (int)sizeof p->addr.sun_path)
        goto fail;
    p->fd = socket(AF_UNIX, SOCK_DGRAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
    if (p->fd < 0)
        goto fail;
    if (bind(p->fd, (struct sockaddr *)&p->addr, sizeof p->addr) < 0)
        goto fail;
    p->bound = TRUE;
    if (chmod(p->addr.sun_path, 0600) != 0)
        goto fail;
    // Isolate our process from the user's per-application GTK module list.
    if (!g_setenv("XDG_CONFIG_HOME", p->dir, TRUE))
        goto fail;
    if (!g_setenv("GSETTINGS_BACKEND", "memory", TRUE))
        goto fail;
    if (!g_setenv("PADTOUCH_SOCKET", p->addr.sun_path, TRUE))
        goto fail;
    return TRUE;
fail:
    probe_close(p);
    return FALSE;
}
