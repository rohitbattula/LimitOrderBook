# C++ Limit Order Book

A high-performance limit order book and matching engine implemented in C++20.

The project implements core exchange-style order matching functionality including
limit orders, market orders, price-time priority, partial fills, cancellations,
modifications, and trade generation.

In addition to correctness, the project focuses on performance engineering through
mixed-workload benchmarking, per-operation latency analysis, CPU affinity,
Linux `perf` profiling, and memory-allocation optimization.

---

## Features

- Limit orders
- Market orders
- Buy and sell order books
- Price-time priority
- Automatic matching of crossing orders
- Partial fills
- Order cancellation
- Order modification
- Trade generation
- Best bid / best ask queries
- Average O(1) order lookup by order ID
- Configurable preallocation of the order lookup table
- GoogleTest test suite
- Mixed-workload throughput benchmarking
- Per-operation latency measurement
- p50 / p99 / p99.9 latency statistics
- CPU-pinned benchmark execution
- Linux `perf` profiling

---

## Matching Rules

Orders are matched using **price-time priority**.

### Buy Orders

Buy orders prioritize:

1. Higher price
2. Earlier arrival time at the same price

### Sell Orders

Sell orders prioritize:

1. Lower price
2. Earlier arrival time at the same price

Orders at the same price level therefore execute in FIFO order.

### Crossing Limit Orders

An incoming limit order executes against resting liquidity while compatible
prices are available.

For example:

```text
SELL BOOK

10100    100
10050     50
10020    100
----------------
10000    Incoming BUY @ 10050
```

The incoming buy order can execute against asks priced at or below `10050`.

Matching continues until:

1. the incoming order is completely filled,
2. no compatible resting liquidity remains, or
3. the limit price prevents further execution.

If a limit order still has remaining quantity after matching, the remainder
rests in the book.

### Market Orders

Market orders execute against the best available opposing prices.

Unlike limit orders, unfilled market-order quantity does **not** rest in the
book.

---

## Architecture

The primary order-processing path is:

```text
                       Incoming Order
                              |
                              v
                       +-------------+
                       | submitOrder |
                       +------+------+
                              |
                    +---------+---------+
                    |                   |
                    v                   v
                  BUY                  SELL
                    |                   |
                    v                   v
             Match against         Match against
                 asks                  bids
                    |                   |
                    +---------+---------+
                              |
                              v
                       Generate Trades
                              |
                    Remaining quantity?
                         /          \
                       yes           no
                        |             |
                        v             v
                  Limit order        Done
                        |
                        v
                   Rest in Book
```

The `OrderBook` therefore performs both matching and maintenance of resting
liquidity.

---

# Data Structures

The implementation combines ordered price-level containers with a hash-based
order lookup table.

## Bid Book

Conceptually, the bid side uses:

```cpp
std::map<Price, PriceLevel, std::greater<Price>>
```

Bid prices are maintained in descending order.

Therefore:

```cpp
bids_.begin()
```

provides access to the highest bid price.

---

## Ask Book

The ask side uses:

```cpp
std::map<Price, PriceLevel>
```

Ask prices are maintained in ascending order.

Therefore:

```cpp
asks_.begin()
```

provides access to the lowest ask price.

---

## Price Levels

Orders at the same price are stored in FIFO order using:

```cpp
std::list<Order>
```

Conceptually:

```text
Price 10000

+---------+     +---------+     +---------+
| Order 1 | --> | Order 7 | --> | Order 9 |
+---------+     +---------+     +---------+
   oldest                           newest
```

This preserves time priority while also allowing an order to be erased
efficiently when its iterator is already known.

---

## Order Lookup

Finding an arbitrary order by searching through every price level would be
expensive.

The implementation therefore maintains:

```cpp
std::unordered_map<OrderId, OrderLocation>
```

The lookup path is conceptually:

```text
Order ID
   |
   v
+-------------------+
| unordered_map     |
+-------------------+
   |
   +---- side
   |
   +---- price
   |
   +---- list iterator
              |
              v
       +-------------+
       |    Order    |
       +-------------+
```

This gives average O(1) lookup by order ID and allows cancellation and
modification to locate resting orders without scanning the entire book.

---

# Supported Operations

## Submit Order

```cpp
book.submitOrder(order);
```

A submitted order is first checked for matching opportunities.

If the order is a limit order and quantity remains after matching, the
remaining quantity is inserted into the appropriate price level.

---

## Cancel Order

```cpp
book.cancelOrder(id);
```

The order lookup table identifies the side, price level, and order iterator.

The order can then be removed directly from its price level.

If the price level becomes empty, the price level itself is removed.

---

## Modify Order

```cpp
book.modifyOrder(
    id,
    newPrice,
    newQuantity
);
```

The implementation supports modifying an existing resting order's price and/or
quantity according to the matching-engine logic.

---

## Best Bid

```cpp
book.bestBid();
```

Returns the highest resting bid when one exists.

---

## Best Ask

```cpp
book.bestAsk();
```

Returns the lowest resting ask when one exists.

---

## Trades

Successful matches generate trade records that can be accessed through the
order book.

The benchmark periodically clears accumulated trades to prevent the benchmark
from becoming dominated by indefinite growth of the trade-history container.

---

# Testing

Correctness is verified using **GoogleTest**.

The current test suite contains:

```text
26 tests
```

The tests cover behavior including:

- order insertion
- best bid
- best ask
- crossing limit orders
- market orders
- partial fills
- multiple price levels
- price priority
- FIFO/time priority
- cancellation
- modification
- invalid order IDs
- trade generation
- remaining order quantities
- empty-book behavior

Run the tests using:

```bash
ctest \
    --test-dir cmake-build-release \
    --output-on-failure
```

---

# Benchmarking

Performance testing uses a synthetic mixed order-flow workload designed to
exercise multiple matching-engine paths rather than measuring only insertion.

The benchmark uses:

```text
10,000,000 events
```

per throughput run.

The workload distribution is:

| Operation | Distribution |
|---|---:|
| Resting limit orders | 60% |
| Crossing limit orders | 15% |
| Market orders | 10% |
| Cancels | 10% |
| Modifications | 5% |

---

## Why Throughput and Latency Are Measured Separately

Calling a clock before and after every individual operation introduces
measurement overhead.

For this reason, throughput and per-operation latency are measured in separate
benchmark passes.

### Throughput Pass

The clock surrounds the entire workload:

```text
start
  |
  v
10,000,000 events
  |
  v
end
```

Throughput is calculated as:

```text
              events processed
throughput = -------------------
                elapsed time
```

This avoids performing clock calls around every event during the throughput
measurement.

### Latency Pass

For latency measurement, individual operations are timed:

```text
start = steady_clock::now()
            |
            v
     order-book operation
            |
            v
end = steady_clock::now()

latency = end - start
```

The resulting measurements are stored and used to calculate latency
percentiles.

---

# Latency Percentiles

The benchmark reports:

- **p50**
- **p99**
- **p99.9**

### p50

p50 is the median.

A p50 latency of:

```text
40 ns
```

means that 50% of measured operations completed in approximately 40 ns or
less.

### p99

A p99 latency of:

```text
164 ns
```

means approximately 99% of measured operations completed within 164 ns.

### p99.9

p99.9 focuses further into the latency tail.

A p99.9 latency of:

```text
261 ns
```

means approximately 99.9% of measured operations completed within 261 ns.

Tail latency is particularly useful for latency-sensitive systems because an
average alone can hide occasional slow operations.

---

# Benchmark Environment

The project is benchmarked using an optimized Release build.

Build using:

```bash
cmake -S . -B cmake-build-release \
    -DCMAKE_BUILD_TYPE=Release

cmake --build cmake-build-release -j
```

The benchmark process is pinned to a single logical CPU using Linux `taskset`:

```bash
taskset -c 3 \
    ./cmake-build-release/order_book_mixed_benchmark
```

CPU affinity reduces benchmark variability caused by the process migrating
between logical CPUs.

The benchmark was repeated five times on the same pinned CPU.

---

# Performance Results

Performance results are hardware- and system-dependent. These values represent
measurements on the development machine and should not be interpreted as
universal performance guarantees.

## Mixed Workload Throughput

Each run processed:

```text
10,000,000 mixed order events
```

Results:

| Run | Throughput |
|---|---:|
| 1 | 12.31 M events/sec |
| 2 | 12.10 M events/sec |
| 3 | 11.89 M events/sec |
| 4 | 10.47 M events/sec |
| 5 | 12.75 M events/sec |

### Median Throughput

```text
12.1 million events/sec
```

The median is reported rather than selecting the fastest run.

---

## Operation Latency

Representative latency across the CPU-pinned benchmark runs:

| Operation | p50 | p99 | p99.9 |
|---|---:|---:|---:|
| Resting limit | ~40 ns | ~164 ns | ~261 ns |
| Crossing limit | ~35 ns | ~68 ns | ~175 ns |
| Market | ~37 ns | ~278 ns | ~372 ns |
| Cancel | ~43 ns | ~187 ns | ~310 ns |
| Modify | ~21 ns | ~25 ns | ~36 ns |

The p50 measurements are relatively stable across runs, while higher
percentiles show greater variation.

This is expected because tail latency is more sensitive to effects such as:

- cache state
- dynamic memory allocation
- page faults
- operating-system activity
- interrupts
- branch behavior
- scheduler activity

The latency measurements also include the overhead of the
`std::chrono::steady_clock` calls surrounding each operation.

Therefore, these values represent **observed benchmark latency**, not isolated
matching-engine instruction latency.

---

# Profiling

The matching engine was profiled on Linux using `perf`.

A profiling-specific workload is provided so that profiling overhead does not
need to be mixed into the primary benchmark.

Example:

```bash
sudo perf record \
    -g \
    taskset -c 3 \
    ./cmake-build-release/order_book_profile
```

The captured profile can then be inspected using:

```bash
sudo perf report
```

---

## Profiling Observations

Profiling showed significant execution time associated with:

```text
std::unordered_map
std::map
std::list
operator new
malloc
free
```

as well as order-book functions such as:

```text
OrderBook::submitOrder
OrderBook::addRestingOrder
OrderBook::matchBuy
OrderBook::matchSell
OrderBook::cancelOrder
```

This reflects an important property of the current architecture:

```text
std::map
   |
   +-- dynamically allocated tree nodes

std::list
   |
   +-- dynamically allocated order nodes

std::unordered_map
   |
   +-- hash-table nodes / buckets
```

The implementation prioritizes clear matching-engine behavior and efficient
asymptotic operations, but node-based containers introduce pointer chasing and
dynamic allocation.

These results provide concrete directions for future optimization.

---

# Lookup-Table Preallocation

The order-ID lookup table uses:

```cpp
std::unordered_map
```

As the table grows, it may need to:

1. allocate additional buckets,
2. rehash existing entries,
3. redistribute elements.

The order book therefore exposes:

```cpp
book.reserve(expectedOrderCount);
```

For example:

```cpp
book.reserve(1'000'000);
```

This allows the lookup table to reserve capacity before a large workload.

The optimization was evaluated experimentally by benchmarking configurations
with and without preallocation rather than assuming that reservation would
automatically improve performance.

Profiling also showed allocation and hash-table activity among the significant
execution costs, reinforcing memory allocation and container layout as useful
areas for future optimization.

---

# Project Structure

```text
LimitOrderBook/
|
+-- include/
|   |
|   +-- order.h
|   +-- order_book.h
|   +-- trade.h
|
+-- src/
|   |
|   +-- order_book.cpp
|
+-- tests/
|   |
|   +-- order_book_tests.cpp
|
+-- benchmark/
|   |
|   +-- benchmark.cpp
|   +-- mixed_benchmark.cpp
|   +-- profile_benchmark.cpp
|
+-- main.cpp
+-- CMakeLists.txt
+-- README.md
```

---

# Building the Project

## Requirements

- Linux
- C++20-compatible compiler
- CMake
- GoogleTest
- Linux `perf` for profiling

Clone the repository and configure a Release build:

```bash
cmake -S . -B cmake-build-release \
    -DCMAKE_BUILD_TYPE=Release
```

Compile:

```bash
cmake --build cmake-build-release -j
```

---

# Running the Demo

Run:

```bash
./cmake-build-release/LimitOrderBook
```

The demo creates an order book, inserts sample bid and ask orders, and queries
the best bid and best ask.

---

# Running Tests

```bash
ctest \
    --test-dir cmake-build-release \
    --output-on-failure
```

Expected result:

```text
26 tests passed
```

---

# Running the Benchmark

For more repeatable measurements, pin the benchmark to a CPU:

```bash
taskset -c 3 \
    ./cmake-build-release/order_book_mixed_benchmark
```

To repeat the benchmark five times:

```bash
for i in {1..5}; do
    echo "===== RUN $i ====="
    taskset -c 3 \
        ./cmake-build-release/order_book_mixed_benchmark
done
```

---

# Profiling with Linux perf

Record samples:

```bash
sudo perf record \
    -g \
    taskset -c 3 \
    ./cmake-build-release/order_book_profile
```

Inspect the profile:

```bash
sudo perf report
```

`perf.data` files should not be committed to the repository.

---

# Future Improvements

Potential extensions include:

- custom arena / pool allocator for orders
- reducing dynamic allocations
- replacing node-based price-level structures
- improving cache locality
- more compact order-location metadata
- alternative price-index structures
- hardware performance-counter analysis
- branch/cache-miss benchmarking
- allocation-count benchmarking
- historical exchange order-flow replay
- binary market-data ingestion
- additional benchmark workloads

These are intentionally left as future work rather than introducing complexity
without measurement.

---

# Key Takeaways

This project was built not only to implement order matching, but also to
practice performance-oriented C++ development.

It demonstrates:

- C++20
- STL data-structure tradeoffs
- price-time-priority matching
- iterator-based order management
- hash-based order lookup
- correctness testing with GoogleTest
- throughput benchmarking
- latency percentile analysis
- CPU affinity
- Linux performance profiling
- measurement-driven optimization

On the tested machine, the final CPU-pinned mixed workload achieved a median
throughput of approximately:

```text
12.1 million events/sec
```

across five runs while maintaining median measured operation latencies in the
tens-of-nanoseconds range.