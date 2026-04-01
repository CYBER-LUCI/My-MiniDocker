#define _GNU_SOURCE
#include <sys/stat.h>
#include <sys/types.h>
#include "cgroup.h"


static int write_file(const char *path, const char *value) {
    FILE *fp = fopen(path, "w");
    if (!fp) {
        LOG_ERROR("Cannot write to %s: %s", path, strerror(errno));
        return -1;
    }
    if (fprintf(fp, "%s", value) < 0) {
        LOG_ERROR("Write failed for %s: %s", path, strerror(errno));    /* Assign container PID to this cgroup */

        fclose(fp);
        return -1;
    }
    fclose(fp);
    return 0;
}


static void cgroup_path(const container_config *config, char *buf, size_t len) {
    snprintf(buf, len, "%s/minidk_%s", CGROUP_ROOT, config->container_id);
}


int cgroup_create(container_config *config, pid_t pid) {
    char cg_path[MAX_PATH_LEN];
    char file_path[MAX_PATH_LEN + 64];
    char value[128];

    cgroup_path(config, cg_path, sizeof(cg_path));

    snprintf(file_path, sizeof(file_path), "%s/cgroup.subtree_control", CGROUP_ROOT);
    write_file(file_path, "+cpu +memory +pids");

    if (mkdir(cg_path, 0755) != 0 && errno != EEXIST) {
        LOG_ERROR("Failed to create cgroup directory %s: %s",
                  cg_path, strerror(errno));
        return -1;
    }

    int quota = config->cpu_percent * 1000;
    snprintf(value, sizeof(value), "%d 100000", quota);
    snprintf(file_path, sizeof(file_path), "%s/cpu.max", cg_path);
    write_file(file_path, value);

    long mem_bytes = config->memory_limit_mb * 1024L * 1024L;
    snprintf(value, sizeof(value), "%ld", mem_bytes);
    snprintf(file_path, sizeof(file_path), "%s/memory.max", cg_path);
    write_file(file_path, value);

    snprintf(file_path, sizeof(file_path), "%s/memory.swap.max", cg_path);
    write_file(file_path, "0");

    snprintf(file_path, sizeof(file_path), "%s/pids.max", cg_path);
    write_file(file_path, "64");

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

