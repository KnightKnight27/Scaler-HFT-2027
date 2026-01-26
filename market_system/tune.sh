#!/usr/bin/env bash
# Optional local tuning helper. Requires sudo for sysctl changes.
# This script only prints commands; run with sudo to apply.

echo "Recommended sysctl settings for low-latency testing (dry-run)."
echo
echo "To apply: sudo ./tune.sh apply"
echo
if [ "${1:-}" = "apply" ]; then
  echo "Applying tunings (requires sudo)"
  sudo sysctl -w net.core.somaxconn=1024
  sudo sysctl -w net.core.netdev_max_backlog=5000
  sudo sysctl -w net.ipv4.tcp_max_syn_backlog=1024
  sudo sysctl -w net.ipv4.tcp_tw_reuse=1
  sudo sysctl -w net.ipv4.tcp_fastopen=3
  sudo sysctl -w net.ipv4.tcp_low_latency=1 2>/dev/null || true
  exit 0
fi

echo "Suggested commands (dry-run):"
echo "sudo sysctl -w net.core.somaxconn=1024"
echo "sudo sysctl -w net.core.netdev_max_backlog=5000"
echo "sudo sysctl -w net.ipv4.tcp_max_syn_backlog=1024"
echo "sudo sysctl -w net.ipv4.tcp_tw_reuse=1"
echo "sudo sysctl -w net.ipv4.tcp_fastopen=3"
echo "(optional) sudo sysctl -w net.ipv4.tcp_low_latency=1"

echo
echo "You can also run the launcher pinned to cores, e.g. set PUBLISHER_CPU=0 before starting:"
echo "PUBLISHER_CPU=0 ./launch.sh start"
