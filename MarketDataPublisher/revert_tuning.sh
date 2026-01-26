#!/bin/bash
# revert_tuning.sh
# Reverts sysctl changes to typical Linux defaults

echo "Reverting Kernel Tuning to defaults..."

# Defaults (Approximate for standard Linux distros)
sysctl -w net.ipv4.tcp_low_latency=0 2>/dev/null

# Reset Buffer Sizes (Standard values)
sysctl -w net.core.rmem_max=212992
sysctl -w net.core.wmem_max=212992
sysctl -w net.core.rmem_default=212992
sysctl -w net.core.wmem_default=212992

# Reset TCP Buffers
# "4096 87380 6291456" is a common default
sysctl -w net.ipv4.tcp_rmem="4096 87380 6291456"
sysctl -w net.ipv4.tcp_wmem="4096 16384 4194304"

# Reset Window Scaling
sysctl -w net.ipv4.tcp_window_scaling=1

# Reset Slow Start
sysctl -w net.ipv4.tcp_slow_start_after_idle=1

# Reset Fast Open
sysctl -w net.ipv4.tcp_fastopen=1

echo "Reverted to approximate defaults."
