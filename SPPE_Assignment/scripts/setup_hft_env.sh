#!/bin/bash

set -e

# 1. CPU Governor
if command -v cpupower &>/dev/null; then
  cpupower frequency-set -g performance || true
elif command -v cpufreq-set &>/dev/null; then
  cpufreq-set -g performance || true
else
  echo "[WARN] cpupower/cpufreq-set not found, skipping CPU governor."
fi

# 2. Hugepages
sysctl -w vm.nr_hugepages=128


# 3. TCP Stack Tuning for HFT 
echo "[INFO] Applying essential TCP stack tuning for HFT..."
sysctl -w net.core.rmem_max=134217728
sysctl -w net.core.wmem_max=134217728
sysctl -w net.ipv4.tcp_rmem='4096 87380 134217728'
sysctl -w net.ipv4.tcp_wmem='4096 65536 134217728'
sysctl -w net.ipv4.tcp_low_latency=1
sysctl -w net.core.netdev_max_backlog=250000
sysctl -w net.ipv4.tcp_congestion_control=reno


# 4. Print summary
cat /proc/cmdline
echo "---"
cat /proc/meminfo | grep Huge

echo "[INFO] HFT system tuning applied. Reboot may be required for isolcpus/nohz_full/rcu_nocbs."
