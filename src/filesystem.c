#define _GNU_SOURCE
#include <sched.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <fcntl.h>
#include <dirent.h>
#include <sys/sysmacros.h>
#include "filesystem.h"

int pivot_root(const char *new_root, const char *put_old) {
    return syscall(SYS_pivot_root, new_root, put_old);
}


int filesystem_setup(container_config *config) {
    char pivot_dir[MAX_PATH_LEN + 64];

    struct stat st;
    if (stat(config->rootfs, &st) != 0 || !S_ISDIR(st.st_mode)) {
        LOG_ERROR("Rootfs not found: %s", config->rootfs);
        LOG_ERROR("Run ./setup_rootfs.sh first to download Alpine Linux");
        return -1;
    }

    if (mount(NULL, "/", NULL, MS_REC | MS_PRIVATE, NULL) != 0) {
        LOG_ERROR("Failed to set mount propagation to private: %s", strerror(errno));
        return -1;
    }

    if (mount(config->rootfs, config->rootfs, NULL,
              MS_BIND | MS_REC, NULL) != 0) {
        LOG_ERROR("Failed to bind-mount rootfs: %s", strerror(errno));
        return -1;
    }

    snprintf(pivot_dir, sizeof(pivot_dir), "%s/.pivot_old", config->rootfs);
    mkdir(pivot_dir, 0755);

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

    if (chdir("/") != 0) {
        LOG_ERROR("chdir(\"/\") failed: %s", strerror(errno));
        return -1;
    }

    umount2("/.pivot_old", MNT_DETACH);
    rmdir("/.pivot_old");

mount_filesystems:

    mkdir("/proc", 0555);
    if (mount("proc", "/proc", "proc", MS_NOSUID | MS_NODEV | MS_NOEXEC,
              NULL) != 0) {
        LOG_ERROR("Failed to mount /proc: %s", strerror(errno));
        return -1;
    }

    mkdir("/sys", 0555);
    mount("sysfs", "/sys", "sysfs",
          MS_NOSUID | MS_NODEV | MS_NOEXEC | MS_RDONLY, NULL);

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

    mkdir("/tmp", 01777);
    mount("tmpfs", "/tmp", "tmpfs",
          MS_NOSUID | MS_NODEV | MS_STRICTATIME, "mode=1777");

    return 0;
}


int filesystem_cleanup(void) {
    umount2("/tmp", MNT_DETACH);
    umount2("/dev/pts", MNT_DETACH);
    umount2("/dev", MNT_DETACH);
    umount2("/sys", MNT_DETACH);
    umount2("/proc", MNT_DETACH);
    return 0;
}
