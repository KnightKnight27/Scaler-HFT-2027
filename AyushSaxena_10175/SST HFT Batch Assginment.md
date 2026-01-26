## **1\. Objective**

Design and implement a **low-latency market data publishing system** in modern C++ (C++17 or later).

The system simulates how an exchange publishes **real-time bid/ask prices** for a financial instrument and distributes them using:

1. **TCP loopback networking**

2. **Shared Memory (mmap) with a lock-free ring buffer**

---

## **2\. System Overview**

The system consists of **three independent processes**:

### **Process A – Market Data Publisher**

* Generates dummy market data  
* Sends JSON messages over **TCP**  
* Pushes the same data into a **Shared Memory Ring Buffer**

### **Process B – Market Data Consumer over Shared Memory**

* Reads data from **Shared Memory (mmap)**  
* Logs the received messages with timestamps

### **Process C – Market Data Consumer over TCP loopback socket**

* Reads data over **TCP loopback socket**.  
* Logs the received messages with timestamps

Both processes must use:

* **fmt** for logging ( or any other open source logging library). No std::cout please  
* **Optimized clocks** 

  ---

## **3\. Market Data Format**

Each message represents a **quote update**:

`{`  
  `"instrument": "RELIANCE",`  
  `"bid": 2850.25,`  
  `"ask": 2850.75,`  
  `"timestamp_ns": 1234567890123`  
`}`

Values can be **dummy data** but must be realistic.

---

## **4\. Core Requirements**

### **4.1 TCP Server (Publisher)**

* Use **Boost.Asio** or POSIX sockets  
* Runs on **loopback (127.0.0.1)**  
* Sends JSON messages continuously  
* Optional performance tuning:  
  * Disable Nagle’s algorithm:  
  * Non-blocking sockets  
  * Fixed-size buffers

---

### **4.2 Shared Memory Queue (Publisher → Consumer)**

Implement a **Single Producer, Single Consumer (SPSC) Ring Buffer** using:

* `mmap()` or `shm_open()`  
* `std::atomic` with proper **memory ordering**  
* No locks / mutexes  
* Cache-line padding to avoid false sharing

Example structure:

`struct RingBuffer {`  
    `alignas(64) std::atomic<size_t> write_idx;`  
    `alignas(64) std::atomic<size_t> read_idx;`  
    `Message buffer[BUFFER_SIZE];`  
`};`

Example log:

`[12:34:56.123456789] RELIANCE BID=2850.25 ASK=2850.75`

Bonus for:

* Nanosecond timestamps

* Avoiding syscalls in hot paths

---

## **5\. Bonus Points (Performance)**

Extra credit for:

* TCP most optimized with kernel tuning

* CPU affinity ( NUMA .. )

* Memory orders usage

---

## **6\. Submission Instructions**

Submit your work as a **Pull Request** to:

`https://github.com/KnightKnight27/Scaler-HFT-2027`

---

**7\. Deadline**

**26th January 2026**

---

