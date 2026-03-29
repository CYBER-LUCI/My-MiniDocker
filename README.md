# MiniDocker — Lightweight Container Runtime

A lightweight container runtime written in **C** that demonstrates core containerization concepts from the ground up. Built as an OS lab project to understand how modern cloud systems (Docker, Kubernetes) work internally.

## 🎯 What This Project Demonstrates

| OS Concept | Implementation |
|---|---|
| **Process Isolation** | Linux PID, Mount, UTS, Network, IPC namespaces via `clone()` |
| **Resource Control** | cgroups v2 — CPU bandwidth limiting, memory hard limits, PID limits |
| **Virtual Networking** | veth pairs, Linux bridge (`minidk0`), IP assignment |
| **NAT / Firewall** | iptables MASQUERADE for internet access, FORWARD rules |
| **Filesystem Isolation** | `pivot_root()` with Alpine Linux rootfs, private `/proc`, `/sys`, `/dev` |

## 📂 Project Structure

```
mini_docker/
├── Makefile                 # Build system
├── README.md                # This file
├── setup_rootfs.sh          # Download Alpine Linux rootfs
├── include/
│   ├── container.h          # Shared structs, constants, log macros
│   ├── namespace.h          # Namespace function declarations
│   ├── cgroup.h             # Cgroup function declarations
│   ├── network.h            # Network function declarations
│   └── filesystem.h         # Filesystem function declarations
├── src/
│   ├── main.c               # CLI entry point & argument parsing
│   ├── namespace.c          # clone() with namespace flags, parent-child sync
│   ├── cgroup.c             # cgroups v2 CPU, memory, PID limits
│   ├── network.c            # Bridge, veth pairs, NAT/iptables
│   └── filesystem.c         # pivot_root, proc/sys/dev mounts
└── rootfs/                  # Alpine Linux rootfs (created by setup script)
```

## 🏗️ Architecture

```
┌─────────────────────────────────────────────────────────┐
│                    MiniDocker CLI                        │
│              (main.c — argument parsing)                │
├─────────┬──────────┬──────────────┬─────────────────────┤
│Namespace│  Cgroups  │  Networking  │    Filesystem       │
│ Module  │  Module   │   Module     │     Module          │
│         │           │              │                     │
│ clone() │ cpu.max   │ veth pairs   │ pivot_root()        │
│ PID ns  │ mem.max   │ bridge br0   │ mount /proc         │
│ MNT ns  │ pids.max  │ IP assign    │ mount /sys          │
│ UTS ns  │ cgroups   │ iptables     │ mount /dev          │
│ NET ns  │ v2        │ NAT/MASQ     │ Alpine rootfs       │
│ IPC ns  │           │ IP forward   │                     │
└─────────┴──────────┴──────────────┴─────────────────────┘
```

### Network Architecture

```
┌───────────────────────┐       ┌───────────────────────┐
│       Host            │       │   Container           │
│                       │       │   (Net Namespace)     │
│  eth0 ──┐             │       │                       │
│          │             │       │   lo (127.0.0.1)     │
│     ┌────┴───┐        │       │                       │
│     │minidk0 │        │       │   veth_xxx_c          │
│     │10.0.0.1│        │       │   10.0.0.2/24        │
│     └────┬───┘        │       │      │               │
│          │             │       │      │               │
│  veth_xxx_h ──────────│───────│──────┘               │
│                       │ veth  │  gw: 10.0.0.1       │
│  iptables NAT:        │ pair  │                       │
│  MASQUERADE           │       │                       │
└───────────────────────┘       └───────────────────────┘
```

## 🚀 Quick Start

### Prerequisites

- **Linux** (Ubuntu 20.04+ recommended, tested on VirtualBox)
- **GCC** compiler
- **Root privileges** (sudo)
- **iproute2** package (for `ip` command)
- **iptables** package

```bash
# Install prerequisites (Ubuntu/Debian)
sudo apt update
sudo apt install -y gcc make wget iproute2 iptables
```

### Build & Run

```bash
# 1. Build
make

# 2. Download Alpine Linux rootfs (~3 MB)
make setup

# 3. Run a container!
sudo ./minidocker run /bin/sh
```

### Usage

```
sudo ./minidocker run [OPTIONS] <command> [args...]

Options:
  --hostname <name>    Set container hostname       (default: minidk)
  --rootfs   <path>    Root filesystem path         (default: ./rootfs)
  --cpu      <%%>       CPU limit (1-100)            (default: 50)
  --memory   <MB>      Memory limit in MB           (default: 256)
  --ip       <addr>    Container IP address         (default: 10.0.0.2)
  --help               Show help message
```

### Examples

```bash
# Basic shell
sudo ./minidocker run /bin/sh

# Custom hostname with resource limits
sudo ./minidocker run --cpu 25 --memory 128 --hostname alpine /bin/sh

# Custom IP address
sudo ./minidocker run --ip 10.0.0.3 /bin/sh

# Run a specific command
sudo ./minidocker run /bin/sh -c "echo Hello from container!"
```

## 🔬 What to Try Inside the Container

Once inside the container shell:

```bash
# Check hostname
hostname

# Verify PID isolation (you should be PID 1!)
echo $$
ps aux

# Check network
ip addr
ip route

# Ping the host bridge
ping -c 3 10.0.0.1

# Ping the internet (if NAT is working)
ping -c 3 8.8.8.8

# Check cgroup limits (from host in another terminal)
cat /sys/fs/cgroup/minidk_*/cpu.max
cat /sys/fs/cgroup/minidk_*/memory.max

# Exit the container
exit
```

## 📖 OS Concepts Explained

### 1. Linux Namespaces (`namespace.c`)

Namespaces provide **isolation** — they make a process think it has its own private view of the system:

| Namespace | Flag | What It Isolates |
|---|---|---|
| **PID** | `CLONE_NEWPID` | Process IDs — container sees itself as PID 1 |
| **Mount** | `CLONE_NEWNS` | Mount table — container has its own filesystem |
| **UTS** | `CLONE_NEWUTS` | Hostname — container has its own hostname |
| **Network** | `CLONE_NEWNET` | Network stack — isolated interfaces, IPs, routes |
| **IPC** | `CLONE_NEWIPC` | IPC resources — semaphores, message queues |

We use the `clone()` system call with these flags to create a new process in new namespaces.

### 2. Control Groups / cgroups v2 (`cgroup.c`)

Cgroups v2 provides **resource limits** by writing to files in `/sys/fs/cgroup/`:

| File | Purpose | Example |
|---|---|---|
| `cpu.max` | CPU bandwidth limit | `"50000 100000"` = 50% of one core |
| `memory.max` | Hard memory limit | `"268435456"` = 256 MB |
| `pids.max` | Max number of processes | `"64"` |
| `cgroup.procs` | Assign a PID to this cgroup | `"1234"` |

### 3. Virtual Networking (`network.c`)

The network stack uses standard Linux networking primitives:

1. **veth pair**: A virtual ethernet cable with two ends — one in the host, one in the container
2. **Linux bridge**: A virtual switch that connects multiple veth pairs (like a network switch)
3. **NAT/Masquerade**: iptables rules that let containers access the internet through the host's IP

### 4. Filesystem Isolation (`filesystem.c`)

`pivot_root()` is stronger than `chroot()`:
- Changes the root filesystem for the entire mount namespace
- The old root is completely unmounted — no escape possible
- We mount `/proc`, `/sys`, `/dev` inside for tools to work

## 🛠️ Troubleshooting

### "clone() failed: Operation not permitted"
→ Run with `sudo`

### "Rootfs not found"
→ Run `make setup` or `bash setup_rootfs.sh` first

### "Failed to create bridge" or network errors
→ Ensure `iproute2` and `iptables` are installed:
```bash
sudo apt install -y iproute2 iptables
```

### "Could not set CPU/memory limit"
→ Check if your system uses cgroups v2:
```bash
stat -fc %T /sys/fs/cgroup/
# Should print: cgroup2fs
```

### Leftover network interfaces after crash
```bash
sudo ip link delete minidk0 2>/dev/null
sudo iptables -t nat -F
```

### Leftover cgroup after crash
```bash
sudo rmdir /sys/fs/cgroup/minidk_* 2>/dev/null
```

## 📚 References

- `man 2 clone` — Clone system call documentation
- `man 7 namespaces` — Linux namespaces overview
- `man 7 cgroups` — Control groups documentation
- Linux kernel docs: [cgroups v2](https://docs.kernel.org/admin-guide/cgroup-v2.html)
- [Containers from Scratch](https://ericchiang.github.io/post/containers-from-scratch/) — Eric Chiang

## 📝 License

Educational project — MIT License. Built for OS Lab coursework.
