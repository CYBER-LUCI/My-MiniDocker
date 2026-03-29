/*
 * ============================================================================
 *  MiniDocker — Lightweight Container Runtime
 *  cgroup.h — cgroups v2 resource control declarations
 * ============================================================================
 */

#ifndef CGROUP_H
#define CGROUP_H

#include "container.h"

/*
 * cgroup_create() — Create a new cgroup for the container and set limits.
 *
 * Creates:  /sys/fs/cgroup/minidk_<container_id>/
 * Sets:     cpu.max, memory.max
 *
 * @config:  Container configuration with cpu_percent and memory_limit_mb.
 * @pid:     PID of the container process to assign to the cgroup.
 *
 * Returns:  0 on success, -1 on failure.
 */
int cgroup_create(container_config *config, pid_t pid);

/*
 * cgroup_destroy() — Remove the container's cgroup.
 *
 * Removes:  /sys/fs/cgroup/minidk_<container_id>/
 *
 * Returns:  0 on success, -1 on failure.
 */
int cgroup_destroy(container_config *config);

#endif /* CGROUP_H */
