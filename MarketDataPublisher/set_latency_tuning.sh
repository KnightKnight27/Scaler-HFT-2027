#!/bin/bash
# set_latency_tuning.sh
# Requires root privileges

echo "Applying Kernel Tuning for Low Latency..."

# TCP Low Latency Mode (if available)
sysctl -w net.ipv4.tcp_low_latency=1 2>/dev/null || echo "tcp_low_latency not supported on this kernel (deprecated in newer kernels)"

# Increase Max Read/Write Buffer Sizes
sysctl -w net.core.rmem_max=16777216
sysctl -w net.core.wmem_max=16777216
sysctl -w net.core.rmem_default=262144
sysctl -w net.core.wmem_default=262144

# TCP Specific Buffers
sysctl -w net.ipv4.tcp_rmem="4096 87380 16777216"
sysctl -w net.ipv4.tcp_wmem="4096 65536 16777216"

# TCP Window Scaling
sysctl -w net.ipv4.tcp_window_scaling=1

# Disable Slow Start after Idle
sysctl -w net.ipv4.tcp_slow_start_after_idle=0

# Fast Open (Optional)
sysctl -w net.ipv4.tcp_fastopen=3

echo "Tuning applied."
