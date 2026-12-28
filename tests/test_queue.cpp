#include "concurrent_queue.hpp"

#include <atomic>
#include <chrono>
#include <gtest/gtest.h>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace {

struct Task {
    int id;
    std::string label;
    Task(int i, std::string l) : id(i), label(std::move(l)) {}
};

} // namespace

TEST(ConcurrentQueueTest, TryPopOnEmptyReturnsNullopt) {
    ConcurrentQueue<int> q;
    EXPECT_FALSE(q.try_pop().has_value());
    EXPECT_TRUE(q.empty());
    EXPECT_EQ(q.capacity(), 0u);
    EXPECT_FALSE(q.is_closed());
}

TEST(ConcurrentQueueTest, PushAndTryPopFifoOrder) {
    ConcurrentQueue<int> q;
    EXPECT_TRUE(q.push(0));
    EXPECT_TRUE(q.push(20));
    EXPECT_EQ(q.size(), 2u);

    auto first = q.try_pop();
    auto second = q.try_pop();
    ASSERT_TRUE(first.has_value());
    ASSERT_TRUE(second.has_value());
    EXPECT_EQ(*first, 0); /* Ensure real value 0 is distinct from std::nullopt */
    EXPECT_EQ(*second, 20);
    EXPECT_FALSE(q.try_pop().has_value());
}

TEST(ConcurrentQueueTest, SupportsMoveOnlyTypes) {
    ConcurrentQueue<std::unique_ptr<int>> q;
    EXPECT_TRUE(q.push(std::make_unique<int>(99)));

    auto popped = q.try_pop();
    ASSERT_TRUE(popped.has_value());
    EXPECT_EQ(**popped, 99);
}

TEST(ConcurrentQueueTest, EmplaceConstructsInPlace) {
    ConcurrentQueue<Task> q;
    EXPECT_TRUE(q.emplace(42, "compile"));

    auto task = q.try_pop();
    ASSERT_TRUE(task.has_value());
    EXPECT_EQ(task->id, 42);
    EXPECT_EQ(task->label, "compile");
}

TEST(ConcurrentQueueTest, CloseDrainsRemainingItemsThenUnblocks) {
    ConcurrentQueue<int> q;
    q.push(1);
    q.push(2);
    q.close();

    EXPECT_TRUE(q.is_closed());
    EXPECT_FALSE(q.push(3));

    EXPECT_EQ(q.wait_pop(), 1);
    EXPECT_EQ(q.wait_pop(), 2);
    EXPECT_FALSE(q.wait_pop().has_value());
}

TEST(ConcurrentQueueTest, BoundedQueueBlocksProducerUntilPop) {
    ConcurrentQueue<int> q(2);
    EXPECT_EQ(q.capacity(), 2u);
    ASSERT_TRUE(q.push(1));
    ASSERT_TRUE(q.push(2));

    std::atomic<bool> third_pushed{false};
    std::thread producer([&]() {
        bool ok = q.push(3);
        ASSERT_TRUE(ok);
        third_pushed.store(true, std::memory_order_release);
    });

    std::this_thread::sleep_for(std::chrono::milliseconds(40));
    EXPECT_FALSE(third_pushed.load(std::memory_order_acquire));

    EXPECT_EQ(q.wait_pop(), 1);
    producer.join();
    EXPECT_TRUE(third_pushed.load(std::memory_order_acquire));
    EXPECT_EQ(q.wait_pop(), 2);
    EXPECT_EQ(q.wait_pop(), 3);
}

TEST(ConcurrentQueueTest, BoundedQueueCloseUnblocksWaitingProducer) {
    ConcurrentQueue<int> q(1);
    ASSERT_TRUE(q.push(10));

    std::atomic<bool> push_result{true};
    std::thread producer([&]() {
        push_result.store(q.push(20), std::memory_order_release);
    });

    std::this_thread::sleep_for(std::chrono::milliseconds(40));
    q.close();
    producer.join();

    EXPECT_FALSE(push_result.load(std::memory_order_acquire));
    EXPECT_EQ(q.wait_pop(), 10);
    EXPECT_FALSE(q.wait_pop().has_value());
}

TEST(ConcurrentQueueTest, MultiProducerMultiConsumerStress) {
    ConcurrentQueue<int> q;
    std::atomic<long long> consumed_sum{0};
    constexpr int producers = 4;
    constexpr int consumers = 4;
    constexpr int count = 10000;

    std::vector<std::thread> cons_threads;
    for (int i = 0; i < consumers; ++i) {
        cons_threads.emplace_back([&]() {
            while (auto val = q.wait_pop()) {
                consumed_sum.fetch_add(*val, std::memory_order_relaxed);
            }
        });
    }

    std::vector<std::thread> prod_threads;
    for (int p = 0; p < producers; ++p) {
        prod_threads.emplace_back([&]() {
            for (int i = 1; i <= count; ++i) {
                ASSERT_TRUE(q.push(i));
            }
        });
    }

    for (auto& t : prod_threads) t.join();
    q.close();
    for (auto& t : cons_threads) t.join();

    long long expected = static_cast<long long>(producers) * count * (count + 1) / 2;
    EXPECT_EQ(consumed_sum.load(), expected);
}

TEST(ConcurrentQueueTest, BoundedMultiProducerMultiConsumerStress) {
    ConcurrentQueue<int> q(64);
    std::atomic<long long> consumed_sum{0};
    constexpr int producers = 4;
    constexpr int consumers = 4;
    constexpr int count = 5000;

    std::vector<std::thread> cons_threads;
    for (int i = 0; i < consumers; ++i) {
        cons_threads.emplace_back([&]() {
            while (auto val = q.wait_pop()) {
                consumed_sum.fetch_add(*val, std::memory_order_relaxed);
            }
        });
    }

    std::vector<std::thread> prod_threads;
    for (int p = 0; p < producers; ++p) {
        prod_threads.emplace_back([&]() {
            for (int i = 1; i <= count; ++i) {
                ASSERT_TRUE(q.push(i));
            }
        });
    }

    for (auto& t : prod_threads) t.join();
    q.close();
    for (auto& t : cons_threads) t.join();

    long long expected = static_cast<long long>(producers) * count * (count + 1) / 2;
    EXPECT_EQ(consumed_sum.load(), expected);
}
