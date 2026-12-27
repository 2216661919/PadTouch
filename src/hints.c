#include "hints.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

// Standalone builds have no default endpoint. An embedding desktop may
// supply its private socket at build time. An empty variable disables both.
static const char *endpoint(void) {
    const char *path = getenv("PADTOUCH_SOCKET");
#ifdef PADTOUCH_DEFAULT_SOCKET
    if (!path)
        return PADTOUCH_DEFAULT_SOCKET;
#endif
    return path;
}

bool pt_hints_enabled(void) {
    const char *path = endpoint();
    return path && path[0] == '/';
}

static bool publish(const char *message, size_t size) {
    const char *path = endpoint();
    struct sockaddr_un address = {.sun_family = AF_UNIX};
    if (!path || path[0] != '/')
        return false;
    const size_t length = strnlen(path, sizeof(address.sun_path));
    if (length == sizeof(address.sun_path))
        return false;
    memcpy(address.sun_path, path, length + 1);
    struct stat info;
    if (lstat(address.sun_path, &info) != 0 || !S_ISSOCK(info.st_mode) || info.st_uid != getuid() ||
        (info.st_mode & 0077) != 0)
        return false;
    const int fd = socket(AF_UNIX, SOCK_DGRAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
    if (fd < 0)
        return false;
    const ssize_t sent = sendto(fd, message, size, 0, (struct sockaddr *)&address, sizeof(address));
    close(fd);
    return sent == (ssize_t)size;
}

bool pt_hint_show(void) {
    return publish("ime", 3);
}

bool pt_hint_blur(uint32_t window) {
    if (!window)
        return false;
    char message[16];
    const int n = snprintf(message, sizeof(message), "blur%" PRIu32, window);
    return n > 4 && (size_t)n < sizeof(message) && publish(message, (size_t)n);
}
