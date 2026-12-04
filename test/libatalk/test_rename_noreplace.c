/* SPDX-License-Identifier: GPL-2.0-only */
#include "config.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

#include <atalk/unix.h>

int main(void)
{
    char path[] = "/tmp/netatalk-exclusive-XXXXXX";
    struct stat before, after, destination;
    int source, target;
    int rc = EXIT_FAILURE;

    if (!mkdtemp(path)) {
        return EXIT_FAILURE;
    }

    int dir = open(path, O_RDONLY | O_DIRECTORY);

    if (dir < 0) {
        rmdir(path);
        return EXIT_FAILURE;
    }

    source = openat(dir, "source", O_CREAT | O_EXCL | O_WRONLY, 0640);
    target = openat(dir, "target", O_CREAT | O_EXCL | O_WRONLY, 0600);

    if (source < 0 || target < 0 || write(source, "a", 1) != 1 ||
            write(target, "bc", 2) != 2 || fstat(source, &before) != 0 ||
            fstat(target, &destination) != 0) {
        goto cleanup;
    }

    if (unix_rename_noreplace(dir, "source", dir, "target") == 0) {
        goto cleanup;
    }

    if (errno == ENOSYS || errno == EOPNOTSUPP || errno == EINVAL) {
        rc = 77;
        goto cleanup;
    }

    if (errno != EEXIST || fstatat(dir, "target", &after, 0) != 0 ||
            after.st_ino != destination.st_ino || after.st_size != 2 ||
            symlinkat("missing", dir, "link") != 0 ||
            unix_rename_noreplace(dir, "source", dir, "link") == 0 ||
            errno != EEXIST ||
            unix_rename_noreplace(dir, "source", dir, "published") != 0 ||
            fstatat(dir, "published", &after, 0) != 0 ||
            after.st_ino != before.st_ino || after.st_mode != before.st_mode ||
            after.st_size != 1 ||
            unix_rename_noreplace(dir, "source", dir, "unused") == 0 ||
            errno != ENOENT) {
        goto cleanup;
    }

    rc = EXIT_SUCCESS;

cleanup:
    if (source >= 0) {
        close(source);
    }

    if (target >= 0) {
        close(target);
    }

    unlinkat(dir, "source", 0);
    unlinkat(dir, "target", 0);
    unlinkat(dir, "link", 0);
    unlinkat(dir, "published", 0);
    unlinkat(dir, "unused", 0);
    close(dir);
    rmdir(path);
    return rc;
}
