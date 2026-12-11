// Minimal libc shims required by the bundled SQLite unix VFS on Horizon OS (read-only use).
#include <sys/types.h>
#include <unistd.h>

int fchown(int fd, uid_t owner, gid_t group) {
    (void)fd; (void)owner; (void)group;
    return 0;
}

uid_t geteuid(void) { return 0; }
