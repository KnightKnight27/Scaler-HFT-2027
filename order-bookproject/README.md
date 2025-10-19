### Order Book Implementation

- Implemented core APIs: Add Order, Cancel Order, Amend Order, Get Depth Snapshot, Print Book
- Data structures: std::map for sorted price levels, std::list for FIFO ordering, std::unordered_map for O(1) lookup
- Performance: Add/Cancel/Amend O(log N), Get Snapshot O(D)