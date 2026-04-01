#ifndef CONTAINER_H
#define CONTAINER_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/wait.h>

#define LOG_INFO(fmt, ...) \
    fprintf(stdout, "  [INFO]    " fmt "\n", ##__VA_ARGS__)

#define LOG_SUCCESS(fmt, ...) \
    fprintf(stdout, "  [OK]      " fmt "\n", ##__VA_ARGS__)

#define LOG_WARN(fmt, ...) \
    fprintf(stderr, "  [WARN]    " fmt "\n", ##__VA_ARGS__)

#define LOG_ERROR(fmt, ...) \
    fprintf(stderr, "  [ERROR]   " fmt "\n", ##__VA_ARGS__)

#define LOG_STEP(fmt, ...) \
    fprintf(stdout, "  [STEP]    " fmt "\n", ##__VA_ARGS__)

#define LOG_SECTION(title) \
    fprintf(stdout, "\n=============================================================\n" \
                    "  %s\n" \
                    "=============================================================\n", title)

#define CONTAINER_STACK_SIZE    (1024 * 1024)
#define MAX_ID_LEN              32
#define MAX_PATH_LEN            512
#define MAX_CMD_LEN             1024
#define MAX_ARGS                64

#define DEFAULT_HOSTNAME        "minidk"
#define DEFAULT_ROOTFS          "./rootfs"
#define DEFAULT_CPU_PERCENT     50
#define DEFAULT_MEMORY_MB       256
#define DEFAULT_CONTAINER_IP    "10.0.0.2"
#define DEFAULT_BRIDGE_IP       "10.0.0.1"
#define DEFAULT_BRIDGE_NAME     "minidk0"
#define SUBNET_CIDR             "10.0.0.0/24"
#define SUBNET_MASK             "/24"

#define CGROUP_ROOT             "/sys/fs/cgroup"

typedef struct container_config {
    char    hostname[64];         
    char    rootfs[MAX_PATH_LEN]; 
    char   *command;                
    char   *args[MAX_ARGS];       
    int     argc;                
    int     cpu_percent;            
    long    memory_limit_mb;      
    char    container_id[MAX_ID_LEN];
    char    bridge_name[32];        
    char    container_ip[32];       
    char    bridge_ip[32];
    int     pipe_fd[2];
} container_config;

static inline void generate_container_id(char *buf, size_t len) {
    const char charset[] = "abcdef0123456789";
    FILE *f = fopen("/dev/urandom", "r");
    if (!f) {
        snprintf(buf, len, "%x", getpid());
        return;
    }
    size_t i;
    size_t id_len = (len - 1 < 12) ? len - 1 : 12;
    for (i = 0; i < id_len; i++) {
        unsigned char c;
        if (fread(&c, 1, 1, f) != 1) break;
        buf[i] = charset[c % (sizeof(charset) - 1)];
    }
    buf[i] = '\0';
    fclose(f);
}

static inline int run_cmd(const char *cmd) {
    int ret = system(cmd);
    if (ret != 0) {
        LOG_WARN("Command failed: %s", cmd);
    }
    return ret;
}

static inline int run_cmd_quiet(const char *cmd) {
    char quiet_cmd[MAX_CMD_LEN + 32];
    snprintf(quiet_cmd, sizeof(quiet_cmd), "%s >/dev/null 2>&1", cmd);
    return system(quiet_cmd);
}

#endif