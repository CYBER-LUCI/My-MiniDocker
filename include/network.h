#ifndef NETWORK_H
#define NETWORK_H

#include "container.h"

int network_setup(container_config *config, pid_t child_pid);

int network_cleanup(container_config *config);

int detect_host_interface(char *buf, size_t buflen);

#endif
