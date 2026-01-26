#!/bin/bash
# Run as root for maximum performance

set -e

echo "=== HFT Kernel Optimization Setup ==="
echo "This script must be run as root"

if [ "$EUID" -ne 0 ]; then 
    echo "Please run as root"
    exit 1
fi

# 1. Disable CPU frequency scaling
echo "Disabling CPU frequency scaling..."
for cpu in /sys/devices/system/cpu/cpu[0-9]*; do
    if [ -f "$cpu/cpufreq/scaling_governor" ]; then
        echo performance > "$cpu/cpufreq/scaling_governor"
        echo "CPU $(basename $cpu): $(cat $cpu/cpufreq/scaling_governor)"
    fi
done

# 2. Enable huge pages (1GB pages if available, else 2MB)
echo "Enabling huge pages..."
echo 1024 > /proc/sys/vm/nr_hugepages
echo "Huge pages: $(grep HugePages_Total /proc/meminfo)"

# 3. Network optimizations
echo "Optimizing network stack..."
echo 1 > /proc/sys/net/ipv4/tcp_low_latency
echo 0 > /proc/sys/net/ipv4/tcp_slow_start_after_idle
echo 0 > /proc/sys/net/ipv4/tcp_rmem
echo 0 > /proc/sys/net/ipv4/tcp_wmem
echo 16777216 > /proc/sys/net/core/rmem_max
echo 16777216 > /proc/sys/net/core/wmem_max
echo 65536 > /proc/sys/net/core/optmem_max
echo 65536 > /proc/sys/net/core/netdev_max_backlog
echo 1000 > /proc/sys/net/core/somaxconn

# 4. Disable transparent hugepages (causes latency spikes)
echo "Disabling transparent hugepages..."
echo never > /sys/kernel/mm/transparent_hugepage/enabled
echo never > /sys/kernel/mm/transparent_hugepage/defrag

# 5. Reduce swappiness
echo "Reducing swappiness..."
echo 1 > /proc/sys/vm/swappiness

# 6. IRQ affinity - pin network interrupts to CPU 0
echo "Setting IRQ affinity..."
for irq in /proc/irq/[0-9]*; do
    echo 1 > "$irq/smp_affinity" 2>/dev/null || true
done

# 7. Disable watchdogs
echo "Disabling watchdogs..."
echo 0 > /proc/sys/kernel/watchdog
echo 0 > /proc/sys/kernel/nmi_watchdog

# 8. Reduce VM statistics
echo "Reducing VM statistics..."
echo 1 > /proc/sys/vm/stat_interval

# 9. Disable CPU mitigations (WARNING: security trade-off)
echo "Disabling CPU mitigations..."
echo 0 > /sys/kernel/debug/sched/latency_ns
echo 1000000 > /sys/kernel/debug/sched/migration_cost_ns
echo 0 > /sys/kernel/debug/sched/min_granularity_ns
echo 0 > /sys/kernel/debug/sched/wakeup_granularity_ns

# 10. Set real-time priorities
echo "Setting real-time priorities..."
ulimit -r 99

# 11. Lock memory to prevent paging
echo "Locking memory..."
ulimit -l unlimited

# 12. Disable ASLR for deterministic memory layout
echo "Disabling ASLR..."
echo 0 > /proc/sys/kernel/randomize_va_space

# 13. Increase PID limit
echo "Increasing PID limit..."
echo 4194303 > /proc/sys/kernel/pid_max

# 14. Optimize filesystem
echo "Optimizing filesystem..."
echo 0 > /proc/sys/fs/dir-notify-enable
echo 100 > /proc/sys/fs/file-max
echo 50 > /proc/sys/fs/lease-break-time

# 15. Network interface tuning (for loopback)
echo "Tuning loopback interface..."
ifconfig lo txqueuelen 10000
ethtool -K lo rx off tx off sg off tso off gso off gro off lro off
ethtool -C lo rx-usecs 0 tx-usecs 0

# 16. Create cgroup for low latency
echo "Creating cgroup for low latency..."
mkdir -p /sys/fs/cgroup/cpuset/lowlatency
echo 0 > /sys/fs/cgroup/cpuset/lowlatency/cpuset.cpus
echo 0 > /sys/fs/cgroup/cpuset/lowlatency/cpuset.mems
echo 1 > /sys/fs/cgroup/cpuset/lowlatency/cpuset.cpu_exclusive

# 17. Disable power management
echo "Disabling power management..."
for i in /sys/devices/system/cpu/cpu*/cpuidle/state*/disable; do
    echo 1 > "$i" 2>/dev/null || true
done

# 18. Set CPU to maximum frequency
echo "Setting CPU to maximum frequency..."
for cpu in /sys/devices/system/cpu/cpu[0-9]*; do
    if [ -f "$cpu/cpufreq/scaling_max_freq" ]; then
        cat "$cpu/cpufreq/cpuinfo_max_freq" > "$cpu/cpufreq/scaling_max_freq"
    fi
done

echo "=== Kernel optimization complete ==="
echo "System ready for HFT applications"