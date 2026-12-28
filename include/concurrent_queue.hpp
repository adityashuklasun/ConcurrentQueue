#pragma once

#include <condition_variable>
#include <cstddef>
#include <mutex>
#include <optional>
#include <queue>
#include <utility>

/**
 * Thread-safe Multi-Producer Multi-Consumer (MPMC) blocking queue.
 *
 * Pass max_capacity == 0 (default) for an unbounded queue, or a positive
 * value for a bounded queue where push()/emplace() blocks when full.
 * Calling close() unblocks all waiting consumers and producers gracefully.
 */
template <typename T>
class ConcurrentQueue {
public:
    explicit ConcurrentQueue(std::size_t max_capacity = 0)
        : max_capacity_(max_capacity) {}

    ConcurrentQueue(const ConcurrentQueue&) = delete;
    ConcurrentQueue& operator=(const ConcurrentQueue&) = delete;

    /**
     * Pushes a value onto the queue. Returns false if the queue is closed.
     */
    bool push(T value) {
        return emplace(std::move(value));
    }

    /**
     * Constructs an item in place at the back of the queue.
     * On a bounded queue, blocks until space is available or close() is called.
     * Returns false if the queue is closed.
     */
    template <typename... Args>
    bool emplace(Args&&... args){

        std::unique_lock<std::mutex>lock(mtx_);
        if( max_capacity_ > 0 ){
            cv_not_full_.wait(lock,[this](){
                return closed_ || queue_.size()<max_capacity_;
            });
        }
        if(closed_){
            return false;
        }
        queue_.emplace(std::forward<Args>(args)...);
        lock.unlock();
        cv_not_empty_.notify_one();
        return true;
    }

    /**
     * Non-blocking pop. Returns std::nullopt immediately if empty.
     */
    std::optional<T> try_pop() {
        std::optional<T> item;
        {
            std::lock_guard<std::mutex> lock(mtx_);
            if (queue_.empty()) {
                return std::nullopt;
            }
            item.emplace(std::move(queue_.front()));
            queue_.pop();
        }
        if (max_capacity_ > 0) {
            cv_not_full_.notify_one();
        }
        return item;
    }

    /**
     * Blocking pop. Waits until an item is available or the queue is closed and drained.
     * Returns std::nullopt only after close() and all queued items have been consumed.
     */
    std::optional<T> wait_pop() {
        std::optional<T> item;
        {
            std::unique_lock<std::mutex> lock(mtx_);
            cv_not_empty_.wait(lock, [this]() {
                return !queue_.empty() || closed_;
            });
            if (queue_.empty()) {
                return std::nullopt;
            }
            item.emplace(std::move(queue_.front()));
            queue_.pop();
        }
        if (max_capacity_ > 0) {
            cv_not_full_.notify_one();
        }
        return item;
    }

    /**
     * Marks the queue closed and wakes all sleeping consumers and producers.
     * Items already queued before close() remain available to drain.
     */
    void close() {
        {
            std::lock_guard<std::mutex> lock(mtx_);
            closed_ = true;
        }
        cv_not_empty_.notify_all();
        cv_not_full_.notify_all();
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mtx_);
        return queue_.size();
    }

    bool empty() const {
        std::lock_guard<std::mutex> lock(mtx_);
        return queue_.empty();
    }

    bool is_closed() const {
        std::lock_guard<std::mutex> lock(mtx_);
        return closed_;
    }

    std::size_t capacity() const noexcept {
        return max_capacity_;
    }

private:
    const std::size_t max_capacity_;
    /* mutable allows const observers (size/empty/is_closed) to acquire the lock */
    mutable std::mutex mtx_;
    std::condition_variable cv_not_empty_;
    std::condition_variable cv_not_full_;
    std::queue<T> queue_;
    bool closed_ = false;
};
