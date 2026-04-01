#define _GNU_SOURCE
#include <net/if.h>
#include "network.h"

int detect_host_interface(char *buf, size_t buflen) {
    FILE *fp = popen("ip route show default 2>/dev/null | awk '{print $5; exit}'", "r");
    if (!fp) {
        LOG_WARN("Could not detect host interface, defaulting to eth0");
        strncpy(buf, "eth0", buflen);
        return -1;
    }

    if (fgets(buf, (int)buflen, fp) == NULL) {
        pclose(fp);
        LOG_WARN("No default route found, defaulting to eth0");
        strncpy(buf, "eth0", buflen);
        return -1;
    }
    pclose(fp);

    size_t len = strlen(buf);
    if (len > 0 && buf[len - 1] == '\n') {
        buf[len - 1] = '\0';
    }

    if (strlen(buf) == 0) {
        strncpy(buf, "eth0", buflen);
        return -1;
    }

    return 0;
}


static void get_veth_names(const container_config *config,
                           char *host_veth, size_t hlen,
                           char *cont_veth, size_t clen) {
    char short_id[7] = {0};
    strncpy(short_id, config->container_id, 6);
    snprintf(host_veth, hlen, "vth%s_h", short_id);
    snprintf(cont_veth, clen, "vth%s_c", short_id);
}

int network_setup(container_config *config, pid_t child_pid) {
    char cmd[MAX_CMD_LEN];
    char host_veth[IFNAMSIZ];
    char cont_veth[IFNAMSIZ];
    char host_iface[IFNAMSIZ];

    get_veth_names(config, host_veth, sizeof(host_veth),
                   cont_veth, sizeof(cont_veth));

    detect_host_interface(host_iface, sizeof(host_iface));

    snprintf(cmd, sizeof(cmd), "ip link show %s", config->bridge_name);
    if (run_cmd_quiet(cmd) != 0) {
        snprintf(cmd, sizeof(cmd),
                 "ip link add name %s type bridge", config->bridge_name);
        if (run_cmd(cmd) != 0) {
            LOG_ERROR("Failed to create bridge %s", config->bridge_name);
            return -1;
        }

        snprintf(cmd, sizeof(cmd),
                 "ip addr add %s%s dev %s",
                 config->bridge_ip, SUBNET_MASK, config->bridge_name);
        run_cmd(cmd);

        snprintf(cmd, sizeof(cmd), "ip link set %s up", config->bridge_name);
        run_cmd(cmd);
    }

    snprintf(cmd, sizeof(cmd),
             "ip link add %s type veth peer name %s",
             host_veth, cont_veth);
    if (run_cmd(cmd) != 0) {
        LOG_ERROR("Failed to create veth pair");
        return -1;
    }

    snprintf(cmd, sizeof(cmd),
             "ip link set %s master %s", host_veth, config->bridge_name);
    run_cmd(cmd);

    snprintf(cmd, sizeof(cmd), "ip link set %s up", host_veth);
    run_cmd(cmd);

    snprintf(cmd, sizeof(cmd),
             "ip link set %s netns %d", cont_veth, child_pid);
    if (run_cmd(cmd) != 0) {
        LOG_ERROR("Failed to move %s into namespace of PID %d",
                  cont_veth, child_pid);
        return -1;
    }

    snprintf(cmd, sizeof(cmd),
             "nsenter --target %d --net ip link set lo up", child_pid);
    run_cmd(cmd);

    snprintf(cmd, sizeof(cmd),
             "nsenter --target %d --net ip addr add %s%s dev %s",
             child_pid, config->container_ip, SUBNET_MASK, cont_veth);
    run_cmd(cmd);

    snprintf(cmd, sizeof(cmd),
             "nsenter --target %d --net ip link set %s up",
             child_pid, cont_veth);
    run_cmd(cmd);

    snprintf(cmd, sizeof(cmd),
             "nsenter --target %d --net ip route add default via %s",
             child_pid, config->bridge_ip);
    run_cmd(cmd);

    run_cmd_quiet("sysctl -w net.ipv4.ip_forward=1");

    snprintf(cmd, sizeof(cmd),
             "iptables -t nat -C POSTROUTING -s %s -o %s -j MASQUERADE 2>/dev/null || "
             "iptables -t nat -A POSTROUTING -s %s -o %s -j MASQUERADE",
             SUBNET_CIDR, host_iface, SUBNET_CIDR, host_iface);
    run_cmd(cmd);

    snprintf(cmd, sizeof(cmd),
             "iptables -C FORWARD -i %s -o %s -j ACCEPT 2>/dev/null || "
             "iptables -A FORWARD -i %s -o %s -j ACCEPT",
             config->bridge_name, host_iface,
             config->bridge_name, host_iface);
    run_cmd(cmd);

    snprintf(cmd, sizeof(cmd),
             "iptables -C FORWARD -i %s -o %s -j ACCEPT 2>/dev/null || "
             "iptables -A FORWARD -i %s -o %s -j ACCEPT",
             host_iface, config->bridge_name,
             host_iface, config->bridge_name);
    run_cmd(cmd);

    return 0;
}

int network_cleanup(container_config *config) {
    char cmd[MAX_CMD_LEN];
    char host_veth[IFNAMSIZ];
    char cont_veth[IFNAMSIZ];
    char host_iface[IFNAMSIZ];

    get_veth_names(config, host_veth, sizeof(host_veth),
                   cont_veth, sizeof(cont_veth));
    detect_host_interface(host_iface, sizeof(host_iface));

    snprintf(cmd, sizeof(cmd), "ip link delete %s 2>/dev/null", host_veth);
    system(cmd);

    snprintf(cmd, sizeof(cmd),
             "iptables -t nat -D POSTROUTING -s %s -o %s -j MASQUERADE 2>/dev/null",
             SUBNET_CIDR, host_iface);
    system(cmd);

    snprintf(cmd, sizeof(cmd),
             "iptables -D FORWARD -i %s -o %s -j ACCEPT 2>/dev/null",
             config->bridge_name, host_iface);
    system(cmd);

    snprintf(cmd, sizeof(cmd),
             "iptables -D FORWARD -i %s -o %s -j ACCEPT 2>/dev/null",
             host_iface, config->bridge_name);
    system(cmd);

    snprintf(cmd, sizeof(cmd), "ip link set %s down 2>/dev/null", config->bridge_name);
    system(cmd);

    snprintf(cmd, sizeof(cmd), "ip link delete %s 2>/dev/null", config->bridge_name);
    system(cmd);

    return 0;
}

