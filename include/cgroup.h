#ifndef CGROUP_H
#define CGROUP_H

#include "container.h"

int cgroup_create(container_config *config, pid_t pid);

int cgroup_destroy(container_config *config);

#endif
