#!/usr/bin/env bash
#
# System tuning script for low-latency market data system
# Run with: sudo ./tune.sh apply
#

echo "=============================================="
echo "  Low-Latency System Tuning Script"
echo "=============================================="
echo ""

show_help() {
    echo "Usage: $0 [show|apply]"
    echo ""
    echo "Commands:"
    echo "  show   - Display recommended tunings (default)"
    echo "  apply  - Apply all tunings (requires sudo)"
    echo ""
}

show_tunings() {
    echo "Recommended TCP/Network tunings:"
    echo "  net.core.somaxconn=1024              # Increase listen backlog"
    echo "  net.core.netdev_max_backlog=5000     # Increase NIC backlog"
    echo "  net.ipv4.tcp_max_syn_backlog=1024    # Increase SYN backlog"
    echo "  net.ipv4.tcp_tw_reuse=1              # Reuse TIME_WAIT sockets"
    echo "  net.ipv4.tcp_fastopen=3              # Enable TCP Fast Open"
    echo "  net.ipv4.tcp_low_latency=1           # Optimize for latency"
    echo ""
    echo "NOTE: TCP_NODELAY is set in the application code"
    echo ""
    echo "To apply: sudo $0 apply"
}

apply_tunings() {
    if [ "$(id -u)" -ne 0 ]; then
        echo "ERROR: This script must be run with sudo"
        exit 1
    fi
    
    echo "Applying TCP/Network tunings..."
    
    sysctl -w net.core.somaxconn=1024
    sysctl -w net.core.netdev_max_backlog=5000
    sysctl -w net.ipv4.tcp_max_syn_backlog=1024
    sysctl -w net.ipv4.tcp_tw_reuse=1
    sysctl -w net.ipv4.tcp_fastopen=3
    sysctl -w net.ipv4.tcp_low_latency=1 2>/dev/null || echo "tcp_low_latency not available"
    
    echo ""
    echo "Tunings applied successfully!"
    echo ""
    echo "Note: These settings are temporary and will reset on reboot."
    echo "To make permanent, add to /etc/sysctl.conf"
}

case "${1:-show}" in
    show)
        show_tunings
        ;;
    apply)
        apply_tunings
        ;;
    *)
        show_help
        ;;
esac
