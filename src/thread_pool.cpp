#include "thread_pool.hpp"
#include <stdexcept>

ThreadPool::ThreadPool(std::size_t count) {
    if (count == 0) throw std::invalid_argument("线程池大小必须大于 0");
    for (std::size_t i = 0; i < count; ++i)
        workers_.emplace_back([this] { worker_loop(); });
}
ThreadPool::~ThreadPool() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stopping_ = true;
    }
    condition_.notify_all();
    for (auto& worker : workers_) if (worker.joinable()) worker.join();
}
void ThreadPool::enqueue(std::function<void()> task) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (stopping_) throw std::runtime_error("线程池已停止");
        tasks_.push(std::move(task));
    }
    condition_.notify_one();
}
void ThreadPool::worker_loop() {
    for (;;) {
        std::function<void()> task;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            condition_.wait(lock, [this] { return stopping_ || !tasks_.empty(); });
            if (stopping_ && tasks_.empty()) return;
            task = std::move(tasks_.front());
            tasks_.pop();
        }
        task();
    }
}
