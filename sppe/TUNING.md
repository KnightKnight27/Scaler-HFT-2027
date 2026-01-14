# Performance Tuning Guide

This document describes kernel and system tuning for optimal low-latency performance.

## Linux Kernel Tuning (sysctl)

Add these to `/etc/sysctl.conf` or run with `sudo sysctl -w`:

```bash
# TCP buffer sizes (increase for high throughput)
net.core.rmem_max = 16777216
net.core.wmem_max = 16777216
net.ipv4.tcp_rmem = 4096 87380 16777216
net.ipv4.tcp_wmem = 4096 65536 16777216

# Reduce TCP latency
net.ipv4.tcp_low_latency = 1
net.ipv4.tcp_fastopen = 3

# Disable timestamps to reduce overhead
net.ipv4.tcp_timestamps = 0

# Increase backlog for high connection rates
net.core.somaxconn = 4096
net.core.netdev_max_backlog = 5000

# Enable TCP window scaling
net.ipv4.tcp_window_scaling = 1

# Reduce TIME_WAIT sockets
net.ipv4.tcp_fin_timeout = 15
net.ipv4.tcp_tw_reuse = 1
```

## CPU Affinity & Isolation

### Isolate CPUs for real-time processing

Add to kernel boot parameters (GRUB):
```
isolcpus=2,3 nohz_full=2,3 rcu_nocbs=2,3
```

Then run processes pinned to those CPUs:
```bash
./publisher --cpu 2
./shm_consumer --cpu 3
```

### Disable CPU frequency scaling
```bash
# Set performance governor
for cpu in /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor; do
    echo performance | sudo tee $cpu
done
```

## NUMA Considerations

For multi-socket systems, ensure processes and memory are on the same NUMA node:

```bash
# Check NUMA topology
numactl --hardware

# Run on specific NUMA node
numactl --cpunodebind=0 --membind=0 ./publisher --cpu 0
numactl --cpunodebind=0 --membind=0 ./shm_consumer --cpu 1
```

## Shared Memory Tuning

```bash
# Increase shared memory limits
sudo sysctl -w kernel.shmmax=68719476736
sudo sysctl -w kernel.shmall=4294967296

# Enable huge pages for reduced TLB misses (optional)
sudo sysctl -w vm.nr_hugepages=1024
```

## Process Priority

Run with real-time priority (requires root or CAP_SYS_NICE):
```bash
sudo chrt -f 99 ./publisher --rate 10000
sudo chrt -f 99 ./shm_consumer
```

## Interrupt Affinity

Pin network interrupts away from application CPUs:
```bash
# Find IRQ for network interface
cat /proc/interrupts | grep eth0

# Set IRQ affinity to CPU 0 (bitmask)
echo 1 | sudo tee /proc/irq/<IRQ_NUM>/smp_affinity
```

## macOS Tuning

macOS has fewer tuning options, but you can:

```bash
# Increase socket buffer sizes
sudo sysctl -w kern.ipc.maxsockbuf=16777216
sudo sysctl -w net.inet.tcp.sendspace=65536
sudo sysctl -w net.inet.tcp.recvspace=65536

# Disable Nagle (already done in code)
# TCP_NODELAY is set programmatically
```

## Verification

After tuning, verify settings:
```bash
# Check TCP settings
sysctl net.ipv4.tcp_low_latency
sysctl net.core.rmem_max

# Check CPU governor
cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor

# Check NUMA placement
numastat -p <pid>
```

## Expected Latencies

With proper tuning on Linux:
- **Shared Memory (SPSC)**: 50-500 ns
- **TCP Loopback**: 5-50 µs
- **TCP Cross-machine**: 50-500 µs (depends on network)
