#pragma once
// Metis Antique Marketplace Plus v1.2.136 - Thread pool
// Fixed-size worker pool with bounded task queue.
// Replaces the unbounded per-connection std::thread::detach() model.
#include <vector>
#include <queue>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <functional>
#include <atomic>
#include <stdexcept>
#include <string>
#include "logger.hpp"

namespace metis::antique {

class ThreadPool {
public:
    // Create a pool with `workers` threads and a task queue capped at
    // `max_queue` entries. When the queue is full, submit() blocks until
    // a slot opens rather than rejecting work or growing without bound.
    explicit ThreadPool(std::size_t workers, std::size_t max_queue = 512)
        : max_queue_(max_queue), shutdown_(false)
    {
        if (workers == 0) workers = 1;
        threads_.reserve(workers);
        for (std::size_t i = 0; i < workers; ++i)
            threads_.emplace_back([this]() { worker_loop(); });
    }

    ~ThreadPool() { stop(); }

    // Non-copyable, non-movable
    ThreadPool(const ThreadPool&)            = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;

    // Submit a task. Blocks if the queue is at capacity; returns false if
    // the pool has been shut down.
    bool submit(std::function<void()> task) {
        std::unique_lock<std::mutex> lk(mu_);
        // Block until there is room in the queue or the pool shuts down.
        not_full_.wait(lk, [this]() {
            return tasks_.size() < max_queue_ || shutdown_;
        });
        if (shutdown_) return false;
        tasks_.push(std::move(task));
        lk.unlock();
        not_empty_.notify_one();
        return true;
    }

    // Signal all workers to drain remaining tasks and exit.
    void stop() {
        {
            std::lock_guard<std::mutex> lk(mu_);
            shutdown_ = true;
        }
        not_empty_.notify_all();
        not_full_.notify_all();
        for (auto& t : threads_)
            if (t.joinable()) t.join();
        threads_.clear();
    }

    std::size_t worker_count() const { return threads_.size(); }

private:
    void worker_loop() {
        for (;;) {
            std::function<void()> task;
            {
                std::unique_lock<std::mutex> lk(mu_);
                not_empty_.wait(lk, [this]() {
                    return !tasks_.empty() || shutdown_;
                });
                if (tasks_.empty()) return; // shutdown_ and no pending work
                task = std::move(tasks_.front());
                tasks_.pop();
            }
            not_full_.notify_one();
            // v1.2.136 -- an exception escaping task() propagates out of the
            // worker thread function, which is std::terminate: the whole
            // process dies. Contain it here so a single malformed request can
            // never take the server down. The connection is dropped; the
            // per-connection handlers do their own finer-grained recovery.
            try {
                task();
            } catch (const std::exception& e) {
                LOG_ERROR(std::string("Thread pool task threw: ") + e.what());
            } catch (...) {
                LOG_ERROR("Thread pool task threw an unknown exception");
            }
        }
    }

    const std::size_t             max_queue_;
    std::atomic<bool>             shutdown_;
    std::mutex                    mu_;
    std::condition_variable       not_empty_;
    std::condition_variable       not_full_;
    std::queue<std::function<void()>> tasks_;
    std::vector<std::thread>      threads_;
};

} // namespace metis::antique
