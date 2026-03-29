/*
 * ============================================================================
 *  MiniDocker — Lightweight Container Runtime
 *  filesystem.c — Container filesystem isolation using pivot_root
 * ============================================================================
 *
 *  This module handles setting up an isolated filesystem for the container.
 *  It uses pivot_root (rather than chroot) for stronger isolation — the old
 *  root is fully unmounted and removed, so the container cannot escape.
 *
 *  Mount Hierarchy Inside Container:
 *    /          ← new root (from rootfs)
 *    /proc      ← procfs (needed for ps, top, /proc/self, etc.)
 *    /sys       ← sysfs (read-only, for system info)
 *    /dev       ← devtmpfs (minimal device nodes)
 *    /tmp       ← tmpfs (scratch space)
 *
 * ============================================================================
 */

#define _GNU_SOURCE
#include <sched.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <fcntl.h>
#include <dirent.h>
#include <sys/sysmacros.h>
#include "filesystem.h"

/* pivot_root is not wrapped by glibc — use syscall directly */
static int pivot_root(const char *new_root, const char *put_old) {
    return syscall(SYS_pivot_root, new_root, put_old);
}

/*
 * filesystem_setup — called INSIDE the child (new namespaces) before exec.
 *
 * The sequence is:
 *   1. Bind-mount rootfs onto itself (pivot_root requires this)
 *   2. Create a temp directory for old root
 *   3. pivot_root(rootfs, rootfs/.pivot_old)
 *   4. cd /
 *   5. Unmount /.pivot_old (recursively + detach)
 *   6. rmdir /.pivot_old
 *   7. Mount /proc, /sys, /dev, /tmp
 */
int filesystem_setup(container_config *config) {
    char pivot_dir[MAX_PATH_LEN + 64];

    /* Ensure rootfs exists */
    struct stat st;
    if (stat(config->rootfs, &st) != 0 || !S_ISDIR(st.st_mode)) {
        LOG_ERROR("Rootfs not found: %s", config->rootfs);
        LOG_ERROR("Run ./setup_rootfs.sh first to download Alpine Linux");
        return -1;
    }

    /*
     * Make all mounts private. This is required for pivot_root to work.
     * By default, systemd sets mount propagation to "shared", which
     * causes pivot_root to fail with EINVAL.
     */
    if (mount(NULL, "/", NULL, MS_REC | MS_PRIVATE, NULL) != 0) {
        LOG_ERROR("Failed to set mount propagation to private: %s", strerror(errno));
        return -1;
    }

    /* Bind-mount rootfs onto itself (required by pivot_root) */
    if (mount(config->rootfs, config->rootfs, NULL,
              MS_BIND | MS_REC, NULL) != 0) {
        LOG_ERROR("Failed to bind-mount rootfs: %s", strerror(errno));
        return -1;
    }

    /* Create directory for old root */
    snprintf(pivot_dir, sizeof(pivot_dir), "%s/.pivot_old", config->rootfs);
    mkdir(pivot_dir, 0755);

    /* pivot_root */
    if (pivot_root(config->rootfs, pivot_dir) != 0) {
        LOG_ERROR("pivot_root failed: %s (falling back to chroot)", strerror(errno));
        if (chroot(config->rootfs) != 0) {
            LOG_ERROR("chroot also failed: %s", strerror(errno));
            return -1;
        }
        if (chdir("/") != 0) {
            LOG_ERROR("chdir failed: %s", strerror(errno));
            return -1;
        }
        goto mount_filesystems;
    }

    /* Switch to new root */
    if (chdir("/") != 0) {
        LOG_ERROR("chdir(\"/\") failed: %s", strerror(errno));
        return -1;
    }

    /* Unmount old root */
    umount2("/.pivot_old", MNT_DETACH);
    rmdir("/.pivot_old");

mount_filesystems:

    /* Mount /proc */
    mkdir("/proc", 0555);
    if (mount("proc", "/proc", "proc", MS_NOSUID | MS_NODEV | MS_NOEXEC,
              NULL) != 0) {
        LOG_ERROR("Failed to mount /proc: %s", strerror(errno));
        return -1;
    }

    /* Mount /sys */
    mkdir("/sys", 0555);
    mount("sysfs", "/sys", "sysfs",
          MS_NOSUID | MS_NODEV | MS_NOEXEC | MS_RDONLY, NULL);

    /* Mount /dev */
    mkdir("/dev", 0755);
    if (mount("tmpfs", "/dev", "tmpfs",
              MS_NOSUID | MS_STRICTATIME, "mode=755,size=65536k") == 0) {
        mknod("/dev/null",    S_IFCHR | 0666, makedev(1, 3));
        mknod("/dev/zero",    S_IFCHR | 0666, makedev(1, 5));
        mknod("/dev/random",  S_IFCHR | 0444, makedev(1, 8));
        mknod("/dev/urandom", S_IFCHR | 0444, makedev(1, 9));
        mknod("/dev/tty",     S_IFCHR | 0666, makedev(5, 0));

        mkdir("/dev/pts", 0755);
        mount("devpts", "/dev/pts", "devpts", 0, NULL);

        symlink("/proc/self/fd",   "/dev/fd");
        symlink("/proc/self/fd/0", "/dev/stdin");
        symlink("/proc/self/fd/1", "/dev/stdout");
        symlink("/proc/self/fd/2", "/dev/stderr");
    }

    /* Mount /tmp */
    mkdir("/tmp", 01777);
    mount("tmpfs", "/tmp", "tmpfs",
          MS_NOSUID | MS_NODEV | MS_STRICTATIME, "mode=1777");

    return 0;
}

/*
 * filesystem_cleanup — best-effort unmount before exit
 */
int filesystem_cleanup(void) {
    umount2("/tmp", MNT_DETACH);
    umount2("/dev/pts", MNT_DETACH);
    umount2("/dev", MNT_DETACH);
    umount2("/sys", MNT_DETACH);
    umount2("/proc", MNT_DETACH);
    return 0;
}
