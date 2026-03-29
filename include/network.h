/*
 * ============================================================================
 *  MiniDocker — Lightweight Container Runtime
 *  network.h — Virtual network stack declarations
 * ============================================================================
 */

#ifndef NETWORK_H
#define NETWORK_H

#include "container.h"

/*
 * network_setup() — Create the entire virtual network for a container.
 *
 * Steps:
 *   1. Create bridge (minidk0) if it doesn't exist + assign IP
 *   2. Create veth pair (host end + container end)
 *   3. Attach host-side veth to bridge
 *   4. Move container-side veth into container's network namespace
 *   5. Configure container-side: assign IP, bring up, set default route
 *   6. Enable IP forwarding
 *   7. Add iptables NAT masquerade + FORWARD rules
 *
 * @config:    Container configuration.
 * @child_pid: PID of the container process (used to identify its netns).
 *
 * Returns:  0 on success, -1 on failure.
 */
int network_setup(container_config *config, pid_t child_pid);

/*
 * network_cleanup() — Remove the container's virtual network artifacts.
 *
 * Steps:
 *   1. Delete the veth pair (removes both ends)
 *   2. Remove iptables rules
 *   3. Optionally delete the bridge if no more containers use it
 *
 * Returns:  0 on success, -1 on failure.
 */
int network_cleanup(container_config *config);

/*
 * detect_host_interface() — Auto-detect the host's default network interface.
 *
 * Reads the default route to find the outbound interface name.
 *
 * @buf:     Buffer to store interface name.
 * @buflen:  Size of the buffer.
 *
 * Returns:  0 on success, -1 on failure.
 */
int detect_host_interface(char *buf, size_t buflen);

#endif /* NETWORK_H */
