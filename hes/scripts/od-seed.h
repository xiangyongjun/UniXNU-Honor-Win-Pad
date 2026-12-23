// Only seed the volatile Data volume from this boot's verified system volume.
#include <sys/stat.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>

static int od_seed(const char *source, const char *preferences) {
    int in = -1, dir = -1, out = -1, rc = 0;
    char tmp[64] = {0};
    unsigned char buf[4096];
    struct stat st;
    const char *parts[] = {"OpenDirectory", "Configurations"};
    in = open(source, O_RDONLY | O_NOFOLLOW);
    if (in < 0 || fstat(in, &st)) { rc = errno; goto done; }
    if (!S_ISREG(st.st_mode) || st.st_size < 1 || st.st_size > 65536) { rc = EINVAL; goto done; }
    off_t remaining = st.st_size;
    dir = open(preferences, O_RDONLY | O_DIRECTORY | O_NOFOLLOW);
    if (dir < 0) { rc = errno; goto done; }
    for (unsigned i = 0; i < 2; ++i) {
        if (mkdirat(dir, parts[i], 0755) && errno != EEXIST) { rc = errno; goto done; }
        int next = openat(dir, parts[i], O_RDONLY | O_DIRECTORY | O_NOFOLLOW);
        if (next < 0) { rc = errno; goto done; }
        close(dir);
        dir = next;
    }
    if (!fstatat(dir, "Search.plist", &st, AT_SYMLINK_NOFOLLOW)) {
        rc = S_ISREG(st.st_mode) ? EEXIST : EINVAL;
        goto done;
    }
    if (errno != ENOENT) { rc = errno; goto done; }
    snprintf(tmp, sizeof(tmp), ".Search.%u.%u", getpid(), arc4random());
    out = openat(dir, tmp, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW, 0600);
    if (out < 0) { rc = errno; goto done; }
    while (remaining > 0) {
        ssize_t n = read(in, buf, sizeof(buf));
        if (n <= 0 || n > remaining) { rc = n < 0 ? errno : EIO; goto done; }
        for (ssize_t pos = 0; pos < n;) {
            ssize_t w = write(out, buf+pos, n-pos);
            if (w <= 0) { rc = w < 0 ? errno : EIO; goto done; }
            pos += w;
        }
        remaining -= n;
    }
    if (fchmod(out, 0600) || fsync(out) ||
        renameatx_np(dir, tmp, dir, "Search.plist", RENAME_EXCL)) rc = errno;
done:
    if (out >= 0) { close(out); if (rc) unlinkat(dir, tmp, 0); }
    if (dir >= 0) close(dir);
    if (in >= 0) close(in);
    return rc;
}
