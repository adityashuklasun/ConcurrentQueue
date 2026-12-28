# ConcurrentQueue

A header-only, thread-safe Multi-Producer Multi-Consumer (MPMC) blocking queue written in C++17, built with CMake, tested with GoogleTest/CTest, and verified race-free with ThreadSanitizer.

## Features
- **Bounded & Unbounded Modes:** Defaults to unbounded (`capacity == 0`); pass a positive capacity to block producers when full (`cv_not_full_`).
- **Move-Only & In-Place Construction:** Supports `std::unique_ptr<T>` and arbitrary constructors via `push(T)` and perfect-forwarding `emplace(Args&&...)`.
- **Clean Value API:** Uses `std::optional<T>` / `std::nullopt` for `try_pop()` and `wait_pop()` so real values (e.g., `0`) are never confused with an empty queue.
- **Graceful Shutdown:** `close()` wakes both waiting consumers and blocked producers; previously queued items still drain cleanly before `wait_pop()` returns `std::nullopt`.
- **Thread-Safe Observers:** `size()`, `empty()`, and `is_closed()` lock a `mutable std::mutex` so `const` callers remain synchronized.

## Build & Run
```bash
mkdir -p build && cd build
cmake -G Ninja ..
ninja
ctest --output-on-failure
./queue_demo
```

### Run With ThreadSanitizer (Linux / GCC or Clang)
```bash
mkdir -p build_tsan && cd build_tsan
cmake -G Ninja -DENABLE_TSAN=ON ..
ninja
ctest --output-on-failure
./queue_demo
```

## Example Usage
```cpp
#include "concurrent_queue.hpp"

ConcurrentQueue<int> q(64); // bounded capacity of 64 (omit for unbounded)
q.push(1);
q.emplace(2);

if (auto item = q.wait_pop()) {
    // use *item
}
q.close();
```

## Project Layout
```text
include/concurrent_queue.hpp  # Header-only ConcurrentQueue<T>
src/main.cpp                  # Bounded 2-producer / 4-consumer demo
tests/test_queue.cpp          # GoogleTest unit & MPMC stress tests
.github/workflows/ci.yml      # GitHub Actions CI (CTest + ThreadSanitizer)
CMakeLists.txt                # CMake build configuration
```
