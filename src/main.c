#define _GNU_SOURCE
#include "namespace.h"

void print_usage(const char *program) {
    fprintf(stdout,
        "\n"
        "  MiniDocker — Lightweight Container Runtime\n"
        "\n"
        "  USAGE:\n"
        "    sudo %s run [OPTIONS] <command> [args...]\n"
        "\n"
        "  OPTIONS:\n"
        "    --hostname <name>    Container hostname       (default: minidk)\n"
        "    --rootfs   <path>    Root filesystem path     (default: ./rootfs)\n"
        "    --cpu      <%%>       CPU limit (1-100)        (default: 50)\n"
        "    --memory   <MB>      Memory limit in MB       (default: 256)\n"
        "    --ip       <addr>    Container IP address     (default: 10.0.0.2)\n"
        "    --help               Show this help message\n"
        "\n"
        "  EXAMPLES:\n"
        "    sudo %s run /bin/sh\n"
        "    sudo %s run --cpu 25 --memory 128 --hostname box /bin/sh\n"
        "    sudo %s run --ip 10.0.0.3 /bin/sh -c \"echo hello\"\n"
        "\n"
        "  PREREQUISITES:\n"
        "    1. Run ./setup_rootfs.sh to download Alpine Linux rootfs\n"
        "    2. Run as root (sudo)\n"
        "\n",
        program, program, program, program);
}

void init_config(container_config *config) {
    memset(config, 0, sizeof(*config));
    strncpy(config->hostname,    DEFAULT_HOSTNAME,     sizeof(config->hostname) - 1);
    strncpy(config->rootfs,      DEFAULT_ROOTFS,       sizeof(config->rootfs) - 1);
    strncpy(config->bridge_name, DEFAULT_BRIDGE_NAME,  sizeof(config->bridge_name) - 1);
    strncpy(config->container_ip,DEFAULT_CONTAINER_IP, sizeof(config->container_ip) - 1);
    strncpy(config->bridge_ip,   DEFAULT_BRIDGE_IP,    sizeof(config->bridge_ip) - 1);
    config->cpu_percent    = DEFAULT_CPU_PERCENT;
    config->memory_limit_mb = DEFAULT_MEMORY_MB;
    generate_container_id(config->container_id, sizeof(config->container_id));
}

int parse_args(int argc, char **argv, container_config *config) {
    int i;

    if (argc < 2) {
        print_usage(argv[0]);
        return -1;
    }

    if (strcmp(argv[1], "--help") == 0 || strcmp(argv[1], "-h") == 0) {
        print_usage(argv[0]);
        return -1;
    }

    if (strcmp(argv[1], "run") != 0) {
        LOG_ERROR("Unknown command '%s'. Use 'run' to start a container.", argv[1]);
        print_usage(argv[0]);
        return -1;
    }

    for (i = 2; i < argc; i++) {
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            print_usage(argv[0]);
            return -1;
        }
        else if (strcmp(argv[i], "--hostname") == 0) {
            if (++i >= argc) {
                LOG_ERROR("--hostname requires an argument");
                return -1;
            }
            strncpy(config->hostname, argv[i], sizeof(config->hostname) - 1);
        }
        else if (strcmp(argv[i], "--rootfs") == 0) {
            if (++i >= argc) {
                LOG_ERROR("--rootfs requires an argument");
                return -1;
            }
            strncpy(config->rootfs, argv[i], sizeof(config->rootfs) - 1);
        }
        else if (strcmp(argv[i], "--cpu") == 0) {
            if (++i >= argc) {
                LOG_ERROR("--cpu requires an argument");
                return -1;
            }
            config->cpu_percent = atoi(argv[i]);
            if (config->cpu_percent < 1 || config->cpu_percent > 100) {
                printf("--cpu must be between 1 and 100 (got %d)", config->cpu_percent);
                return -1;
            }
        }
        else if (strcmp(argv[i], "--memory") == 0) {
            if (++i >= argc) {
                printf("--memory requires an argument");
                return -1;
            }
            config->memory_limit_mb = atol(argv[i]);
            if (config->memory_limit_mb < 1) {
                printf("--memory must be at least 1 MB");
                return -1;
            }
        }
        else if (strcmp(argv[i], "--ip") == 0) {
            if (++i >= argc) {
                LOG_ERROR("--ip requires an argument");
                return -1;
            }
            strncpy(config->container_ip, argv[i], sizeof(config->container_ip) - 1);
        }
        else if (argv[i][0] == '-' && argv[i][1] == '-') {
            LOG_ERROR("Unknown option '%s'", argv[i]);
            print_usage(argv[0]);
            return -1;
        }
        else {
            break;
        }
    }

    if (i >= argc) {
        LOG_ERROR("No command specified. What should run inside the container?");
        LOG_INFO("Example: sudo %s run /bin/sh", argv[0]);
        return -1;
    }

    config->command = argv[i];
    config->argc = 0;
    for (int j = i; j < argc && config->argc < MAX_ARGS - 1; j++) {
        config->args[config->argc++] = argv[j];
    }
    config->args[config->argc] = NULL;  

    return 0;
}


int main(int argc, char **argv) {
    container_config config;

    init_config(&config);

    if (parse_args(argc, argv, &config) != 0) {
        return EXIT_FAILURE;
    }

    if (geteuid() != 0) {
        LOG_ERROR("MiniDocker requires root privileges.");
        LOG_INFO("Try: sudo %s run %s", argv[0], config.command);
        return EXIT_FAILURE;
    }

    int result = container_start(&config);

    return (result == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
