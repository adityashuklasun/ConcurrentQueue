#include "concurrent_queue.hpp"

#include <atomic>
#include <iostream>
#include <thread>
#include <vector>

int main() {
    constexpr std::size_t queue_capacity = 64;
    constexpr int num_producers = 2;
    constexpr int num_consumers = 4;
    constexpr int items_per_producer = 5000;

    ConcurrentQueue<int> work_queue(queue_capacity);
    std::atomic<long long> total_processed{0};

    std::vector<std::thread> consumers;
    consumers.reserve(num_consumers);
    for (int c = 0; c < num_consumers; ++c) {
        consumers.emplace_back([&work_queue, &total_processed]() {
            while (auto item = work_queue.wait_pop()) {
                total_processed.fetch_add(*item, std::memory_order_relaxed);
            }
        });
    }

    std::vector<std::thread> producers;
    producers.reserve(num_producers);
    for (int p = 0; p < num_producers; ++p) {
        producers.emplace_back([&work_queue, items_per_producer]() {
            for (int i = 1; i <= items_per_producer; ++i) {
                work_queue.push(i);
            }
        });
    }

    /* Join producers before close() so no producer drops remaining items */
    for (auto& p : producers) p.join();
    work_queue.close();
    for (auto& c : consumers) c.join();

    long long expected = static_cast<long long>(num_producers) *
                         items_per_producer * (items_per_producer + 1) / 2;

    std::cout << "Expected sum: " << expected << "\n";
    std::cout << "Actual sum:   " << total_processed.load() << "\n";
    return (total_processed.load() == expected) ? 0 : 1;
}
