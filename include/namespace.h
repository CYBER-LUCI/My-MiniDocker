/*
 * ============================================================================
 *  MiniDocker — Lightweight Container Runtime
 *  namespace.h — Linux namespace isolation declarations
 * ============================================================================
 */

#ifndef NAMESPACE_H
#define NAMESPACE_H

#include "container.h"

/*
 * container_start() — Main entry point to launch a container.
 *
 * 1. Creates a synchronization pipe.
 * 2. Allocates a stack and calls clone() with namespace flags.
 * 3. Parent: configures cgroups + networking, signals child.
 * 4. Child:  sets up filesystem, waits for signal, execvp.
 * 5. Parent: waits for child exit, cleans up.
 *
 * Returns:  0 on success, -1 on failure.
 */
int container_start(container_config *config);

/*
 * container_child() — The function executed inside the new namespaces.
 *                      (Passed to clone() as the child function.)
 */
int container_child(void *arg);

#endif /* NAMESPACE_H */
