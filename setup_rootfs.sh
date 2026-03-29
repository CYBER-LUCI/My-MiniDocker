#!/bin/bash
# ============================================================================
#  MiniDocker — Setup Script
#  Downloads and extracts Alpine Linux mini rootfs for use as container base
# ============================================================================

set -e

ROOTFS_DIR="rootfs"
ALPINE_VERSION="3.19"
ALPINE_RELEASE="3.19.1"
ARCH="x86_64"
ALPINE_URL="https://dl-cdn.alpinelinux.org/alpine/v${ALPINE_VERSION}/releases/${ARCH}/alpine-minirootfs-${ALPINE_RELEASE}-${ARCH}.tar.gz"
TARBALL="alpine-minirootfs-${ALPINE_RELEASE}-${ARCH}.tar.gz"

echo ""
echo "  ┌──────────────────────────────────────────────────────┐"
echo "  │       MiniDocker Rootfs Setup Script                 │"
echo "  └──────────────────────────────────────────────────────┘"
echo ""

# Check if rootfs already exists
if [ -d "$ROOTFS_DIR" ] && [ -f "$ROOTFS_DIR/bin/sh" ]; then
    echo "  ✔  Rootfs already exists at ./$ROOTFS_DIR"
    echo "     To re-download, remove it first: rm -rf $ROOTFS_DIR"
    exit 0
fi

# Create rootfs directory
echo "  ▶  Creating rootfs directory..."
mkdir -p "$ROOTFS_DIR"

# Download Alpine rootfs
echo "  ▶  Downloading Alpine Linux v${ALPINE_RELEASE} (${ARCH})..."
echo "     URL: $ALPINE_URL"
echo ""

if command -v wget &> /dev/null; then
    wget -q --show-progress -O "$ROOTFS_DIR/$TARBALL" "$ALPINE_URL"
elif command -v curl &> /dev/null; then
    curl -L --progress-bar -o "$ROOTFS_DIR/$TARBALL" "$ALPINE_URL"
else
    echo "  ✖  Error: Neither wget nor curl found. Install one and try again."
    exit 1
fi

echo ""

# Extract
echo "  ▶  Extracting rootfs..."
cd "$ROOTFS_DIR"
tar xzf "$TARBALL"
rm -f "$TARBALL"
cd ..

# Copy DNS resolver config so container can resolve hostnames
echo "  ▶  Configuring DNS resolver..."
if [ -f /etc/resolv.conf ]; then
    cp /etc/resolv.conf "$ROOTFS_DIR/etc/resolv.conf"
else
    # Fallback to Google DNS
    echo "nameserver 8.8.8.8" > "$ROOTFS_DIR/etc/resolv.conf"
    echo "nameserver 8.8.4.4" >> "$ROOTFS_DIR/etc/resolv.conf"
fi

echo ""
echo "  ✔  Alpine Linux rootfs ready at ./$ROOTFS_DIR"
echo ""
echo "  Contents:"
ls -la "$ROOTFS_DIR/" | head -20
echo ""
echo "  You can now run:"
echo "    sudo ./minidocker run /bin/sh"
echo ""
