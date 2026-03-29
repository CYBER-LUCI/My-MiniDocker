/*
 * ============================================================================
 *  MiniDocker — Lightweight Container Runtime
 *  namespace.c — Process isolation using Linux namespaces + clone()
 * ============================================================================
 *
 *  This module is the heart of the container runtime. It uses clone() with
 *  namespace flags to create a fully isolated child process, then coordinates
 *  with the parent to set up cgroups, networking, and filesystem.
 *
 *  Synchronization Protocol (via pipe):
 *  ────────────────────────────────────
 *    Parent                          Child (new namespaces)
 *      │                               │
 *      │  clone() ──────────────────>   │ (born in new PID/MNT/UTS/NET ns)
 *      │                               │
 *      │  setup cgroups                 │  setup filesystem (pivot_root)
 *      │  setup networking              │  [BLOCKED reading pipe]
 *      │                               │
 *      │  write(pipe, "OK") ────────>   │  read(pipe) → unblocked
 *      │                               │  execvp(command)
 *      │                               │
 *      │  waitpid(child) <──────────    │  process runs...
 *      │                               │  exit
 *      │  cleanup cgroups               │
 *      │  cleanup networking            │
 *      │  done                          │
 *
 * ============================================================================
 */

#define _GNU_SOURCE
#include <sched.h>
#include <signal.h>
#include <sys/mount.h>
#include <limits.h>
#include "namespace.h"
#include "cgroup.h"
#include "network.h"
#include "filesystem.h"

/* ──────────────────────────────────────────────────────────────────────────── *
 *  container_child — The function that runs inside the new namespaces.
 *
 *  This is the entry point for clone(). It receives a pointer to the
 *  container_config struct.
 *
 *  Sequence:
 *    1. Set hostname (UTS namespace)
 *    2. Set up filesystem (mount namespace)
 *    3. Wait for parent to finish network setup (pipe sync)
 *    4. Close pipe
 *    5. Execute the target command
 * ──────────────────────────────────────────────────────────────────────────── */
int container_child(void *arg) {
    container_config *config = (container_config *)arg;
    char buf;

    /* Step 1: Set hostname */
    if (sethostname(config->hostname, strlen(config->hostname)) != 0) {
        LOG_ERROR("sethostname failed: %s", strerror(errno));
        return -1;
    }

    /* Step 2: Set up filesystem */
    if (filesystem_setup(config) != 0) {
        LOG_ERROR("Filesystem setup failed");
        return -1;
    }

    /* Step 3: Wait for parent to finish network setup */
    close(config->pipe_fd[1]);
    if (read(config->pipe_fd[0], &buf, 1) != 1) {
        LOG_ERROR("Failed to read sync signal from parent: %s", strerror(errno));
        return -1;
    }
    close(config->pipe_fd[0]);

    /* Step 4: Print container info */
    fprintf(stdout, "\n");
    fprintf(stdout, "  Container Started\n");
    fprintf(stdout, "  -----------------\n");
    fprintf(stdout, "  ID:       %s\n", config->container_id);
    fprintf(stdout, "  Hostname: %s\n", config->hostname);
    fprintf(stdout, "  IP:       %s\n", config->container_ip);
    fprintf(stdout, "  CPU:      %d%%\n", config->cpu_percent);
    fprintf(stdout, "  Memory:   %ld MB\n", config->memory_limit_mb);
    fprintf(stdout, "  Command:  %s\n", config->command);
    fprintf(stdout, "\n");

    /* Step 5: Execute the target command */
    if (execvp(config->command, config->args) != 0) {
        LOG_ERROR("execvp('%s') failed: %s", config->command, strerror(errno));
        return -1;
    }

    return 0;
}

int container_start(container_config *config) {
    pid_t child_pid;
    int   child_status;

    /* Resolve rootfs to absolute path */
    {
        char abs_rootfs[MAX_PATH_LEN];
        if (realpath(config->rootfs, abs_rootfs) == NULL) {
            LOG_ERROR("Cannot resolve rootfs path '%s': %s",
                      config->rootfs, strerror(errno));
            return -1;
        }
        strncpy(config->rootfs, abs_rootfs, MAX_PATH_LEN - 1);
        config->rootfs[MAX_PATH_LEN - 1] = '\0';
    }

    /* Create synchronization pipe */
    if (pipe(config->pipe_fd) != 0) {
        LOG_ERROR("Failed to create pipe: %s", strerror(errno));
        return -1;
    }

    /* Allocate child stack */
    char *stack = malloc(CONTAINER_STACK_SIZE);
    if (!stack) {
        LOG_ERROR("Failed to allocate stack for container process");
        return -1;
    }
    char *stack_top = stack + CONTAINER_STACK_SIZE;

    /* Clone with namespace flags */
    int clone_flags = CLONE_NEWPID | CLONE_NEWNS | CLONE_NEWUTS |
                      CLONE_NEWNET | CLONE_NEWIPC | SIGCHLD;

    child_pid = clone(container_child, stack_top, clone_flags, config);

    if (child_pid == -1) {
        LOG_ERROR("clone() failed: %s", strerror(errno));
        LOG_ERROR("Make sure you are running as root (sudo)");
        free(stack);
        return -1;
    }

    /* Parent sets up cgroups */
    if (cgroup_create(config, child_pid) != 0) {
        LOG_WARN("Cgroup setup failed -- container will run without resource limits");
    }

    /* Parent sets up networking */
    if (network_setup(config, child_pid) != 0) {
        LOG_WARN("Network setup failed -- container will have no network");
    }

    /* Signal child to proceed */
    close(config->pipe_fd[0]);
    char sig = 'G';
    if (write(config->pipe_fd[1], &sig, 1) != 1) {
        LOG_ERROR("Failed to signal child: %s", strerror(errno));
    }
    close(config->pipe_fd[1]);

    /* Wait for child to exit */
    if (waitpid(child_pid, &child_status, 0) == -1) {
        LOG_ERROR("waitpid failed: %s", strerror(errno));
    }

    fprintf(stdout, "\n  Container Stopped\n");

    if (WIFEXITED(child_status)) {
        int exit_code = WEXITSTATUS(child_status);
        if (exit_code == 0) {
            fprintf(stdout, "  Exit code: 0 (normal)\n");
        } else {
            fprintf(stdout, "  Exit code: %d\n", exit_code);
        }
    } else if (WIFSIGNALED(child_status)) {
        fprintf(stdout, "  Killed by signal: %d (%s)\n",
                WTERMSIG(child_status), strsignal(WTERMSIG(child_status)));
    }

    /* Cleanup */
    cgroup_destroy(config);
    network_cleanup(config);
    free(stack);

    fprintf(stdout, "  Cleanup complete.\n\n");

    return WIFEXITED(child_status) ? WEXITSTATUS(child_status) : -1;
}

