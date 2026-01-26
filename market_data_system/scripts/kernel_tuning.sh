#!/bin/bash
#
# Kernel tuning script for HFT market data system
# Run with sudo: sudo ./kernel_tuning.sh
#

set -e

echo "=========================================="
echo "HFT Kernel Tuning Script"
echo "=========================================="

# Check if running as root
if [ "$EUID" -ne 0 ]; then
    echo "ERROR: This script must be run as root (use sudo)"
    exit 1
fi

# Detect OS
OS=$(uname -s)

if [ "$OS" = "Linux" ]; then
    echo "Applying Linux kernel tuning..."

    # TCP Performance
    sysctl -w net.ipv4.tcp_low_latency=1 || echo "tcp_low_latency not available"
    sysctl -w net.ipv4.tcp_sack=1
    sysctl -w net.ipv4.tcp_timestamps=1
    sysctl -w net.ipv4.tcp_window_scaling=1

    # Increase max buffer sizes (128MB)
    sysctl -w net.core.rmem_max=134217728
    sysctl -w net.core.wmem_max=134217728
    sysctl -w net.core.rmem_default=16777216
    sysctl -w net.core.wmem_default=16777216

    # TCP buffer auto-tuning
    sysctl -w net.ipv4.tcp_rmem="4096 87380 134217728"
    sysctl -w net.ipv4.tcp_wmem="4096 65536 134217728"
    sysctl -w net.ipv4.tcp_mem="134217728 134217728 134217728"

    # Reduce TIME_WAIT sockets
    sysctl -w net.ipv4.tcp_tw_reuse=1
    sysctl -w net.ipv4.tcp_fin_timeout=15

    # Increase connection backlog
    sysctl -w net.core.somaxconn=4096
    sysctl -w net.ipv4.tcp_max_syn_backlog=8192

    # Network device queue length
    sysctl -w net.core.netdev_max_backlog=5000

    # Disable TCP slow start after idle
    sysctl -w net.ipv4.tcp_slow_start_after_idle=0

    # Use BBR congestion control if available
    if sysctl -a 2>/dev/null | grep -q "tcp_available_congestion_control.*bbr"; then
        sysctl -w net.ipv4.tcp_congestion_control=bbr
        echo "BBR congestion control enabled"
    else
        echo "BBR not available, using default congestion control"
    fi

    # Fast TCP connection establishment
    sysctl -w net.ipv4.tcp_fastopen=3

    # Reduce keepalive time
    sysctl -w net.ipv4.tcp_keepalive_time=60
    sysctl -w net.ipv4.tcp_keepalive_intvl=10
    sysctl -w net.ipv4.tcp_keepalive_probes=6

    # CPU governor - set to performance mode
    for governor_path in /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor; do
        if [ -f "$governor_path" ]; then
            echo performance > "$governor_path" 2>/dev/null || echo "Could not set $governor_path to performance"
        fi
    done
    echo "CPU governor set to performance mode"

    # Disable transparent huge pages (for predictable latency)
    if [ -f /sys/kernel/mm/transparent_hugepage/enabled ]; then
        echo never > /sys/kernel/mm/transparent_hugepage/enabled
        echo "Transparent huge pages disabled"
    fi

    echo "Linux kernel tuning complete"

elif [ "$OS" = "Darwin" ]; then
    echo "macOS detected - limited tuning available..."

    # macOS has fewer tunable parameters
    # Increase socket buffer sizes
    sysctl -w kern.ipc.maxsockbuf=16777216 || echo "Could not set maxsockbuf"
    sysctl -w net.inet.tcp.sendspace=1048576 || echo "Could not set sendspace"
    sysctl -w net.inet.tcp.recvspace=1048576 || echo "Could not set recvspace"

    # TCP tuning
    sysctl -w net.inet.tcp.delayed_ack=0 || echo "Could not disable delayed ACK"
    sysctl -w net.inet.tcp.mssdflt=1460 || echo "Could not set MSS"

    echo "macOS tuning complete (limited options available)"

else
    echo "Unknown OS: $OS"
    echo "Manual tuning may be required"
    exit 1
fi

echo "=========================================="
echo "Kernel tuning complete!"
echo "=========================================="
echo ""
echo "Verify settings with:"
if [ "$OS" = "Linux" ]; then
    echo "  sysctl -a | grep tcp"
    echo "  cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor"
else
    echo "  sysctl -a | grep net.inet.tcp"
fi
