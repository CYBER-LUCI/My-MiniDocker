/*
 * ============================================================================
 *  MiniDocker — Lightweight Container Runtime
 *  filesystem.h — Container filesystem setup declarations
 * ============================================================================
 */

#ifndef FILESYSTEM_H
#define FILESYSTEM_H

#include "container.h"

/*
 * filesystem_setup() — Set up the container's isolated filesystem.
 *
 * Steps:
 *   1. Bind-mount rootfs onto itself (required for pivot_root)
 *   2. Create .pivot_old directory inside rootfs
 *   3. pivot_root() to switch the root filesystem
 *   4. chdir("/") into the new root
 *   5. Unmount and remove the old root
 *   6. Mount /proc (essential for PID namespace)
 *   7. Mount /sys (read-only)
 *   8. Mount /dev (minimal tmpfs with basic devices)
 *   9. Mount /tmp
 *
 * @config:  Container configuration with rootfs path.
 *
 * Returns:  0 on success, -1 on failure.
 */
int filesystem_setup(container_config *config);

/*
 * filesystem_cleanup() — Cleanup mounts (called before container exit).
 *
 * Unmounts /proc, /sys, /dev, /tmp.
 *
 * Returns:  0 on success (best-effort, ignores individual failures).
 */
int filesystem_cleanup(void);

#endif /* FILESYSTEM_H */
