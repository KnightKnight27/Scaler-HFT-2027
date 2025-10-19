# 🧩 Limit Order Book (C++17)

An in-memory **Limit Order Book** designed for ultra-low latency operations, written in modern C++17.  
This implementation simulates how exchanges maintain and update real-time bid/ask data with microsecond-level performance.

---

## 📘 Overview

The system efficiently manages buy/sell limit orders, supporting insertion, cancellation, amendment, and top-level snapshots.  
It maintains strict **FIFO** priority within each price level and uses **cache-friendly data structures** for high throughput.

