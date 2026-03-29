/*
 * ============================================================================
 *  MiniDocker — Lightweight Container Runtime
 *  cgroup.c — cgroups v2 resource control (CPU + Memory)
 * ============================================================================
 *
 *  This module manages resource limits for containers using cgroups v2.
 *  cgroups v2 uses a unified hierarchy mounted at /sys/fs/cgroup.
 *
 *  For each container we create:
 *    /sys/fs/cgroup/minidk_<container_id>/
 *
 *  And configure:
 *    cpu.max     — CPU bandwidth limit (quota/period in µs)
 *    memory.max  — Hard memory limit (in bytes)
 *    memory.swap.max — Swap limit (set to 0 to disable swap)
 *    pids.max    — Max number of processes
 *    cgroup.procs — Assign the container PID
 *
 *  Cleanup:
 *    The container cgroup directory is removed when the container exits.
 *    This requires that no processes are running in the cgroup (the main
 *    container process must have exited first).
 *
 * ============================================================================
 */

#define _GNU_SOURCE
#include <sys/stat.h>
#include <sys/types.h>
#include "cgroup.h"

/* ──────────────────────────────────────────────────────────────────────────── *
 *  Helper: Write a string to a file (used for cgroup control files)
 * ──────────────────────────────────────────────────────────────────────────── */
static int write_file(const char *path, const char *value) {
    FILE *fp = fopen(path, "w");
    if (!fp) {
        LOG_ERROR("Cannot write to %s: %s", path, strerror(errno));
        return -1;
    }
    if (fprintf(fp, "%s", value) < 0) {
        LOG_ERROR("Write failed for %s: %s", path, strerror(errno));
        fclose(fp);
        return -1;
    }
    fclose(fp);
    return 0;
}

/* ──────────────────────────────────────────────────────────────────────────── *
 *  Helper: Build the cgroup path for this container
 * ──────────────────────────────────────────────────────────────────────────── */
static void cgroup_path(const container_config *config, char *buf, size_t len) {
    snprintf(buf, len, "%s/minidk_%s", CGROUP_ROOT, config->container_id);
}

/* ──────────────────────────────────────────────────────────────────────────── *
 *  cgroup_create — Create cgroup, set limits, assign PID
 * ──────────────────────────────────────────────────────────────────────────── */
int cgroup_create(container_config *config, pid_t pid) {
    char cg_path[MAX_PATH_LEN];
    char file_path[MAX_PATH_LEN + 64];
    char value[128];

    cgroup_path(config, cg_path, sizeof(cg_path));

    /* Enable controllers in parent cgroup */
    snprintf(file_path, sizeof(file_path), "%s/cgroup.subtree_control", CGROUP_ROOT);
    write_file(file_path, "+cpu +memory +pids");

    /* Create the container's cgroup directory */
    if (mkdir(cg_path, 0755) != 0 && errno != EEXIST) {
        LOG_ERROR("Failed to create cgroup directory %s: %s",
                  cg_path, strerror(errno));
        return -1;
    }

    /* Set CPU limit */
    int quota = config->cpu_percent * 1000;
    snprintf(value, sizeof(value), "%d 100000", quota);
    snprintf(file_path, sizeof(file_path), "%s/cpu.max", cg_path);
    write_file(file_path, value);

    /* Set memory limit */
    long mem_bytes = config->memory_limit_mb * 1024L * 1024L;
    snprintf(value, sizeof(value), "%ld", mem_bytes);
    snprintf(file_path, sizeof(file_path), "%s/memory.max", cg_path);
    write_file(file_path, value);

    /* Disable swap */
    snprintf(file_path, sizeof(file_path), "%s/memory.swap.max", cg_path);
    write_file(file_path, "0");

    /* Set PID limit */
    snprintf(file_path, sizeof(file_path), "%s/pids.max", cg_path);
    write_file(file_path, "64");

    /* Assign container PID to this cgroup */
    snprintf(value, sizeof(value), "%d", pid);
    snprintf(file_path, sizeof(file_path), "%s/cgroup.procs", cg_path);
    if (write_file(file_path, value) != 0) {
        LOG_ERROR("Failed to assign PID %d to cgroup", pid);
        return -1;
    }

    return 0;
}

int cgroup_destroy(container_config *config) {
    char cg_path[MAX_PATH_LEN];
    cgroup_path(config, cg_path, sizeof(cg_path));

    int retries = 5;
    while (retries-- > 0) {
        if (rmdir(cg_path) == 0 || errno == ENOENT) {
            return 0;
        }
        usleep(200000);
    }
    return -1;
}

