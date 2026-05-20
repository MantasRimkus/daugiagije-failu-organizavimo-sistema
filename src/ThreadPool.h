#ifndef THREAD_POOL_H
#define THREAD_POOL_H

#include <condition_variable>
#include <functional>
#include <future>
#include <mutex>
#include <queue>
#include <thread>
#include <vector>

class ThreadPool {
public:
    explicit ThreadPool(size_t threadCount);
    ~ThreadPool();

    template <class F>
    auto enqueue(F task) -> std::future<decltype(task())> {
        using ReturnType = decltype(task());

        auto wrappedTask = std::make_shared<std::packaged_task<ReturnType()>>(std::move(task));
        std::future<ReturnType> result = wrappedTask->get_future();

        {
            std::unique_lock<std::mutex> lock(queueMutex);
            tasks.emplace([wrappedTask]() {
                (*wrappedTask)();
            });
        }

        condition.notify_one();
        return result;
    }

private:
    std::vector<std::thread> workers;
    std::queue<std::function<void()>> tasks;

    std::mutex queueMutex;
    std::condition_variable condition;
    bool stop;
};

#endif